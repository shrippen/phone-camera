#pragma once

#include <QByteArray>
#include <QSize>
#include <QVideoFrame>
#include <QtTypes>
#include <camera/NdkCameraCaptureSession.h>
#include <camera/NdkCameraDevice.h>
#include <camera/NdkCameraManager.h>
#include <camera/NdkCameraMetadata.h>
#include <functional>
#include <memory>

namespace PhoneCamera {

// One camera of the system that sends pictures: opened, one request that repeats, closed. Android
// only (camera2). What a picture is asked for (exposure, zoom, tone curve) is its users'
// part, who write it into the request (change()).
//
//   open ── device ── readers ── session ── repeat ──> picture, result ... lost
//                                        └─ shoot ───> photo
//
// A picture is shown from the camera's own memory (lent_picture.h), copied only when too many are out.
class CameraStream
{
public:
    // All on threads of the system.
    struct Events {
        // A picture and the sensor's time for it.
        std::function<void(qint64 time, QVideoFrame)> picture;
        // What the camera did for a picture.
        std::function<void(const ACameraMetadata *result)> result;
        // What shoot() asked for, in that order; only with a photo size.
        std::function<void(QByteArray jpeg)> photo;
        // The system took the camera, or does not do what was ordered.
        std::function<void()> lost;
    };
    // Writes into the request that repeats.
    using Prepare = std::function<void(ACaptureRequest *)>;

    CameraStream();
    ~CameraStream();
    CameraStream(const CameraStream &) = delete;
    CameraStream &operator=(const CameraStream &) = delete;

    // Calls `see` with each camera of the system, until it says it has found its own.
    enum class Search { GoOn, Found };
    void look(const std::function<Search(const char *id, const ACameraMetadata *facts)> &see) const;

    struct Sizes {
        QSize picture;
        // None: no photos.
        QSize photo;
    };
    // All of these only order it and return at once; the system does it in that order
    // (camera_thread.h). What fails is told as `lost`.
    //
    // Opens `id`. One opened before is closed.
    void open(const char *id, Sizes sizes, Events events, Prepare prepare);
    // Nothing more comes once this returns.
    void close();
    bool isOpen() const { return m_run != nullptr; }
    // Writes into the request that repeats; from the next picture on. On the camera's thread: what
    // it needs it holds itself.
    void change(Prepare change);
    // One photo, its picture turned by `turn` degrees to stand upright.
    void shoot(int turn);

private:
    // The camera while it is open, with all the system holds pointers to.
    struct Run;

    std::shared_ptr<ACameraManager> m_manager;
    std::shared_ptr<Run> m_run;
};

} // namespace PhoneCamera
