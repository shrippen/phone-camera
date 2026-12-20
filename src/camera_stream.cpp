#include "camera_stream.h"

#include "android_camera.h"
#include "camera_thread.h"
#include "lent_picture.h"
#include "picture_limit.h"

#include <QElapsedTimer>
#include <QDebug>
#include <media/NdkImageReader.h>
#include <mutex>
#include <string>

namespace PhoneCamera {

namespace {

// Those lent, the newest taken and one the camera writes.
constexpr int kPictures = LentPicture::Most + 2;
constexpr int kPhotos = 2;

// Who hears of a camera's events. They come on the system's threads, also just after it was told
// to stop: shutting waits for the one being told and lets none in after it.
class Door
{
public:
    explicit Door(CameraStream::Events events)
        : m_events(std::move(events))
    {
    }

    template<typename Tell>
    void in(Tell tell)
    {
        const std::lock_guard lock(m_telling);
        if (m_open) {
            tell(m_events);
        }
    }
    void shut()
    {
        const std::lock_guard lock(m_telling);
        m_open = false;
        m_events = {};
    }

private:
    std::mutex m_telling;
    bool m_open = true;
    CameraStream::Events m_events;
};

// Where the camera writes one kind of picture. A lent picture holds it, so it may outlive the
// camera; it goes with the last one (never on its own thread, which would wait for itself: that
// one lends only while the camera holds it too).
class Reader : public std::enable_shared_from_this<Reader>
{
public:
    enum class Kind { Picture, Photo };

    Reader(std::shared_ptr<Door> door, Kind kind, QSize size)
        : m_door(std::move(door))
        , m_kind(kind)
        , m_size(size)
    {
    }
    ~Reader()
    {
        if (m_reader) {
            AImageReader_delete(m_reader);
        }
    }
    Reader(const Reader &) = delete;
    Reader &operator=(const Reader &) = delete;

    // Where the camera writes; null if it cannot.
    ANativeWindow *window()
    {
        const bool photo = m_kind == Kind::Photo;
        const int32_t format = photo ? AIMAGE_FORMAT_JPEG : AIMAGE_FORMAT_YUV_420_888;
        if (AImageReader_new(m_size.width(), m_size.height(), format, photo ? kPhotos : kPictures, &m_reader) != AMEDIA_OK) {
            m_reader = nullptr;
            return nullptr;
        }
        m_listener = {this, [](void *self, AImageReader *) { static_cast<Reader *>(self)->onImage(); }};
        ANativeWindow *window = nullptr;
        const bool made = AImageReader_setImageListener(m_reader, &m_listener) == AMEDIA_OK
            && AImageReader_getWindow(m_reader, &window) == AMEDIA_OK;
        return made ? window : nullptr;
    }

private:
    void onImage()
    {
        m_door->in([this](CameraStream::Events &events) {
            // Of the pictures only the latest; that would drop a photo.
            const auto acquire = m_kind == Kind::Photo ? AImageReader_acquireNextImage : AImageReader_acquireLatestImage;
            AImage *image = nullptr;
            if (acquire(m_reader, &image) != AMEDIA_OK || !image) {
                return;
            }
            if (m_kind == Kind::Photo) {
                onPhoto(image, events);
            } else {
                onPicture(image, events);
            }
        });
    }

    void onPicture(AImage *image, CameraStream::Events &events)
    {
        int64_t time = 0;
        const bool timed = AImage_getTimestamp(image, &time) == AMEDIA_OK;
        const AndroidCamera::Planes planes = AndroidCamera::planes(image, m_size);
        if (timed && planes.direct() && m_lent.take()) {
            events.picture(time, LentPicture::frame(planes.format, planes.data, [self = shared_from_this(), image] {
                AImage_delete(image);
                self->m_lent.back();
            }));
            return;
        }

        QVideoFrame frame = AndroidCamera::copy(planes);
        AImage_delete(image);
        if (timed && frame.isValid()) {
            events.picture(time, std::move(frame));
        }
    }

    static void onPhoto(AImage *image, CameraStream::Events &events)
    {
        uint8_t *bytes = nullptr;
        int count = 0;
        if (AImage_getPlaneData(image, 0, &bytes, &count) == AMEDIA_OK) {
            events.photo(QByteArray(reinterpret_cast<const char *>(bytes), count));
        }
        AImage_delete(image);
    }

    std::shared_ptr<Door> m_door;
    Kind m_kind;
    QSize m_size;
    PictureLimit m_lent{LentPicture::Most};
    AImageReader *m_reader = nullptr;
    // The system keeps a pointer to it.
    AImageReader_ImageListener m_listener{};
};

} // namespace

// Only on the camera's thread, but for `door`.
struct CameraStream::Run {
    // What the camera sends to one reader.
    struct Output {
        std::shared_ptr<Reader> reader;
        ACaptureSessionOutput *output = nullptr;
        ACameraOutputTarget *target = nullptr;

        ~Output()
        {
            if (target) {
                ACameraOutputTarget_free(target);
            }
            if (output) {
                ACaptureSessionOutput_free(output);
            }
        }
    };

    Run(std::shared_ptr<ACameraManager> system, Events events)
        : manager(std::move(system))
        , door(std::make_shared<Door>(std::move(events)))
    {
    }

    // Takes the system's time.
    ~Run()
    {
        QElapsedTimer clock;
        clock.start();
        if (session) {
            ACameraCaptureSession_stopRepeating(session);
            ACameraCaptureSession_close(session);
        }
        if (device) {
            ACameraDevice_close(device);
        }
        if (request) {
            ACaptureRequest_free(request);
        }
        if (outputs) {
            ACaptureSessionOutputContainer_free(outputs);
        }
        qInfo().noquote() << "timing camera:closed" << clock.elapsed();
    }
    Run(const Run &) = delete;
    Run &operator=(const Run &) = delete;

    bool open(const char *id, Sizes sizes, const Prepare &prepare)
    {
        deviceEvents = {this, [](void *self, ACameraDevice *) { tellLost(self); },
                        [](void *self, ACameraDevice *, int) { tellLost(self); }};
        if (ACameraManager_openCamera(manager.get(), id, &deviceEvents, &device) != ACAMERA_OK
            || ACaptureSessionOutputContainer_create(&outputs) != ACAMERA_OK) {
            return false;
        }
        if (!connect(pictures, Reader::Kind::Picture, sizes.picture)) {
            return false;
        }
        if (sizes.photo.isValid() && !connect(photos, Reader::Kind::Photo, sizes.photo)) {
            return false;
        }
        return start(prepare) && repeat();
    }

    static void tellLost(void *self) { static_cast<Run *>(self)->check(false); }

    void check(bool done)
    {
        if (!done) {
            door->in([](Events &events) { events.lost(); });
        }
    }

    bool connect(Output &to, Reader::Kind kind, QSize size)
    {
        to.reader = std::make_shared<Reader>(door, kind, size);
        ANativeWindow *window = to.reader->window();
        return window && ACaptureSessionOutput_create(window, &to.output) == ACAMERA_OK
            && ACaptureSessionOutputContainer_add(outputs, to.output) == ACAMERA_OK
            && ACameraOutputTarget_create(window, &to.target) == ACAMERA_OK;
    }

    bool start(const Prepare &prepare)
    {
        const bool made = ACameraDevice_createCaptureRequest(device, TEMPLATE_PREVIEW, &request) == ACAMERA_OK
            && ACaptureRequest_addTarget(request, pictures.target) == ACAMERA_OK;
        if (!made) {
            return false;
        }
        prepare(request);

        const auto nothing = [](void *, ACameraCaptureSession *) {};
        sessionEvents = {this, nothing, nothing, nothing};
        return ACameraDevice_createCaptureSession(device, outputs, &sessionEvents, &session) == ACAMERA_OK;
    }

    bool repeat()
    {
        ACameraCaptureSession_captureCallbacks events{};
        events.context = this;
        events.onCaptureCompleted = [](void *self, ACameraCaptureSession *, ACaptureRequest *, const ACameraMetadata *result) {
            static_cast<Run *>(self)->door->in([result](Events &to) { to.result(result); });
        };
        return ACameraCaptureSession_setRepeatingRequest(session, &events, 1, &request, nullptr) == ACAMERA_OK;
    }

    bool shoot(int turn)
    {
        ACaptureRequest *still = nullptr;
        if (!photos.target || ACameraDevice_createCaptureRequest(device, TEMPLATE_STILL_CAPTURE, &still) != ACAMERA_OK) {
            return false;
        }
        const int32_t degrees = turn;
        const bool asked = ACaptureRequest_addTarget(still, photos.target) == ACAMERA_OK
            && ACaptureRequest_setEntry_i32(still, ACAMERA_JPEG_ORIENTATION, 1, &degrees) == ACAMERA_OK
            && ACameraCaptureSession_capture(session, nullptr, 1, &still, nullptr) == ACAMERA_OK;
        ACaptureRequest_free(still);
        return asked;
    }

    std::shared_ptr<ACameraManager> manager;
    std::shared_ptr<Door> door;
    // The system keeps pointers to these.
    ACameraDevice_StateCallbacks deviceEvents{};
    ACameraCaptureSession_stateCallbacks sessionEvents{};
    // After the session, which writes into them until it is closed.
    Output pictures;
    Output photos;
    ACameraDevice *device = nullptr;
    ACaptureSessionOutputContainer *outputs = nullptr;
    ACaptureRequest *request = nullptr;
    ACameraCaptureSession *session = nullptr;
};

CameraStream::CameraStream()
    : m_manager(ACameraManager_create(), ACameraManager_delete)
{
}

CameraStream::~CameraStream()
{
    close();
}

void CameraStream::look(const std::function<Search(const char *, const ACameraMetadata *)> &see) const
{
    ACameraIdList *ids = nullptr;
    if (ACameraManager_getCameraIdList(m_manager.get(), &ids) != ACAMERA_OK) {
        return;
    }
    Search search = Search::GoOn;
    for (int i = 0; i < ids->numCameras && search == Search::GoOn; ++i) {
        ACameraMetadata *facts = nullptr;
        if (ACameraManager_getCameraCharacteristics(m_manager.get(), ids->cameraIds[i], &facts) != ACAMERA_OK) {
            continue;
        }
        search = see(ids->cameraIds[i], facts);
        ACameraMetadata_free(facts);
    }
    ACameraManager_deleteCameraIdList(ids);
}

void CameraStream::open(const char *id, Sizes sizes, Events events, Prepare prepare)
{
    close();
    m_run = std::make_shared<Run>(m_manager, std::move(events));
    CameraThread::instance().run([run = m_run, id = std::string(id), sizes, prepare = std::move(prepare)] {
        QElapsedTimer clock;
        clock.start();
        run->check(run->open(id.c_str(), sizes, prepare));
        qInfo().noquote() << "timing camera:opened" << clock.elapsed();
    });
}

void CameraStream::close()
{
    if (!m_run) {
        return;
    }
    m_run->door->shut();
    CameraThread::instance().run([run = std::move(m_run)]() mutable { run.reset(); });
    m_run = nullptr;
}

void CameraStream::change(Prepare change)
{
    if (!m_run) {
        return;
    }
    CameraThread::instance().run([run = m_run, change = std::move(change)] {
        if (run->session) {
            change(run->request);
            run->check(run->repeat());
        }
    });
}

void CameraStream::shoot(int turn)
{
    if (!m_run) {
        return;
    }
    CameraThread::instance().run([run = m_run, turn] { run->check(run->session && run->shoot(turn)); });
}

} // namespace PhoneCamera
