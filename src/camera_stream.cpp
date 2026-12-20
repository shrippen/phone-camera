#include "camera_stream.h"

#include "camera_thread.h"
#include "lent_picture.h"
#include "picture_layout.h"
#include "picture_limit.h"

#include <QElapsedTimer>
#include <QDebug>
#include <media/NdkImageReader.h>
#include <mutex>
#include <optional>
#include <string>

namespace PhoneCamera {

namespace {

// Those lent, the newest taken and one the camera writes.
constexpr int kPictures = LentPicture::Most + 2;
constexpr int kPhotos = 2;

// Whether the system did a step. If not, the log says which and Android's number for why: the app
// hears at most that the camera is lost or that there is none.
static_assert(int(ACAMERA_OK) == 0 && int(AMEDIA_OK) == 0);
bool did(const char *step, int status, const char *of = "")
{
    if (status == 0) {
        return true;
    }
    qWarning().noquote() << "camera:failed" << step << of << status;
    return false;
}

// Where a picture's bytes lie; nothing if it cannot be read.
std::optional<PictureLayout::Raw> raw(const AImage *image)
{
    PictureLayout::Raw found;
    for (int i = 0; i < int(found.planes.size()); ++i) {
        PictureLayout::Plane &plane = found.planes[i];
        const bool read = AImage_getPlaneData(image, i, &plane.bytes, &plane.size) == AMEDIA_OK
            && AImage_getPlaneRowStride(image, i, &plane.row) == AMEDIA_OK
            && AImage_getPlanePixelStride(image, i, &plane.step) == AMEDIA_OK;
        if (!read) {
            return {};
        }
    }
    return found;
}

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
    // For the log.
    static const char *nameOf(Kind kind) { return kind == Kind::Photo ? "of photos" : "of pictures"; }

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
        const int kept = photo ? kPhotos : kPictures;
        if (!did("reader", AImageReader_new(m_size.width(), m_size.height(), format, kept, &m_reader), nameOf(m_kind))) {
            m_reader = nullptr;
            return nullptr;
        }
        m_listener = {this, [](void *self, AImageReader *) { static_cast<Reader *>(self)->onImage(); }};
        ANativeWindow *window = nullptr;
        const bool made = did("listener", AImageReader_setImageListener(m_reader, &m_listener), nameOf(m_kind))
            && did("window", AImageReader_getWindow(m_reader, &window), nameOf(m_kind));
        return made ? window : nullptr;
    }

private:
    void onImage()
    {
        m_door->in([this](CameraStream::Events &events) {
            // Of the pictures only the latest; that would drop a photo.
            const auto acquire = m_kind == Kind::Photo ? AImageReader_acquireNextImage : AImageReader_acquireLatestImage;
            AImage *image = nullptr;
            const int acquired = acquire(m_reader, &image);
            if (acquired != AMEDIA_OK || !image) {
                // The next picture comes by itself, another photo does not.
                if (m_kind == Kind::Photo) {
                    did("photo image", acquired);
                }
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
        const std::optional<PictureLayout::Raw> found = raw(image);
        if (!timed || !found) {
            AImage_delete(image);
            return;
        }

        const PictureLayout::Planes planes = PictureLayout::planes(*found, m_size);
        if (planes.direct() && m_lent.take()) {
            events.picture(time, LentPicture::frame(planes.format, planes.data, [self = shared_from_this(), image] {
                AImage_delete(image);
                self->m_lent.back();
            }));
            return;
        }

        QVideoFrame frame = PictureLayout::copy(planes);
        AImage_delete(image);
        if (frame.isValid()) {
            events.picture(time, std::move(frame));
        }
    }

    static void onPhoto(AImage *image, CameraStream::Events &events)
    {
        uint8_t *bytes = nullptr;
        int count = 0;
        if (did("photo bytes", AImage_getPlaneData(image, 0, &bytes, &count))) {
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
        deviceEvents = {this, [](void *self, ACameraDevice *) { tellLost(self, "disconnected", ACAMERA_ERROR_CAMERA_DISCONNECTED); },
                        [](void *self, ACameraDevice *, int why) { tellLost(self, "device", why); }};
        if (!did("open", ACameraManager_openCamera(manager.get(), id, &deviceEvents, &device))
            || !did("outputs", ACaptureSessionOutputContainer_create(&outputs))) {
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

    // `why` of the device's error is its own ERROR_CAMERA_*, not a camera_status_t.
    static void tellLost(void *self, const char *what, int why) { static_cast<Run *>(self)->check(did(what, why)); }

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
        return window && did("output", ACaptureSessionOutput_create(window, &to.output), Reader::nameOf(kind))
            && did("add output", ACaptureSessionOutputContainer_add(outputs, to.output), Reader::nameOf(kind))
            && did("target", ACameraOutputTarget_create(window, &to.target), Reader::nameOf(kind));
    }

    bool start(const Prepare &prepare)
    {
        const bool made = did("request", ACameraDevice_createCaptureRequest(device, TEMPLATE_PREVIEW, &request))
            && did("add target", ACaptureRequest_addTarget(request, pictures.target));
        if (!made) {
            return false;
        }
        prepare(request);

        const auto nothing = [](void *, ACameraCaptureSession *) {};
        sessionEvents = {this, nothing, nothing, nothing};
        return did("session", ACameraDevice_createCaptureSession(device, outputs, &sessionEvents, &session));
    }

    bool repeat()
    {
        ACameraCaptureSession_captureCallbacks events{};
        events.context = this;
        events.onCaptureCompleted = [](void *self, ACameraCaptureSession *, ACaptureRequest *, const ACameraMetadata *result) {
            static_cast<Run *>(self)->door->in([result](Events &to) { to.result(result); });
        };
        return did("repeat", ACameraCaptureSession_setRepeatingRequest(session, &events, 1, &request, nullptr));
    }

    bool shoot(int turn)
    {
        ACaptureRequest *still = nullptr;
        if (!photos.target || !did("photo request", ACameraDevice_createCaptureRequest(device, TEMPLATE_STILL_CAPTURE, &still))) {
            return false;
        }
        const int32_t degrees = turn;
        // Taken on and not done; the photo then never comes.
        ACameraCaptureSession_captureCallbacks events{};
        events.onCaptureFailed = [](void *, ACameraCaptureSession *, ACaptureRequest *, ACameraCaptureFailure *failure) {
            did("photo capture", failure->reason);
        };
        const bool asked = did("photo target", ACaptureRequest_addTarget(still, photos.target))
            && did("photo turn", ACaptureRequest_setEntry_i32(still, ACAMERA_JPEG_ORIENTATION, 1, &degrees))
            && did("photo", ACameraCaptureSession_capture(session, &events, 1, &still, nullptr));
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
    if (!did("list", ACameraManager_getCameraIdList(m_manager.get(), &ids))) {
        return;
    }
    Search search = Search::GoOn;
    for (int i = 0; i < ids->numCameras && search == Search::GoOn; ++i) {
        ACameraMetadata *facts = nullptr;
        if (!did("facts", ACameraManager_getCameraCharacteristics(m_manager.get(), ids->cameraIds[i], &facts))) {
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
        const bool opened = run->open(id.c_str(), sizes, prepare);
        if (opened) {
            qInfo().noquote() << "timing camera:opened" << clock.elapsed();
        }
        run->check(opened);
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
