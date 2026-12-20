#pragma once

#include "camera_hold.h"
#include "photo_camera.h"
#include "picture_limit.h"

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVideoSink>
#include <QtQml/qqmlregistration.h>
#include <functional>
#include <memory>

namespace PhoneCamera {

// The main back camera for a page: its picture, upright however the phone is held, and photos.
// It asks for the permission, on Android lets go of the camera while the app is out of sight, takes
// it back after, and starts anew when another app had it. A page needs no more than this:
//
//   LiveCamera {
//       id: camera
//       active: page.visible
//       videoSink: output.videoSink          // of a VideoOutput; also sends each frame to who reads it
//       onPhotoTaken: jpeg => ...
//   }
//   Button { enabled: camera.ready && !camera.photoWaiting; onClicked: camera.takePhoto() }
//   Label { visible: camera.error !== LiveCamera.NoError }
class LiveCamera : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(bool photoWaiting READ photoWaiting NOTIFY photoWaitingChanged)
    Q_PROPERTY(int photoRows READ photoRows WRITE setPhotoRows NOTIFY photoRowsChanged)
    Q_PROPERTY(Error error READ error NOTIFY errorChanged)
    Q_PROPERTY(QVideoSink *videoSink READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged)

public:
    // Denied: the person refused it. Missing: the phone has none. Failed: it sends no picture.
    enum Error { NoError, Denied, Missing, Failed };
    Q_ENUM(Error)

    // Where its camera comes from; a test gives its own.
    using Make = std::function<std::unique_ptr<PhotoCamera>()>;

    explicit LiveCamera(QObject *parent = nullptr, Make make = &PhotoCamera::make);
    ~LiveCamera() override;

    // The page wants the camera. Set again after an error it tries anew.
    bool active() const;
    void setActive(bool active);
    // Pictures come; the shutter works.
    bool ready() const;
    // A photo is on its way; until it is here or lost there is no other.
    bool photoWaiting() const;
    // The least height of a photo (Android); from the next start on.
    int photoRows() const;
    void setPhotoRows(int rows);
    Error error() const;

    QVideoSink *videoSink() const;
    void setVideoSink(QVideoSink *sink);

    // False when there is none to come: not ready, or one is on its way.
    Q_INVOKABLE bool takePhoto();

Q_SIGNALS:
    void activeChanged();
    void readyChanged();
    void photoWaitingChanged();
    void photoRowsChanged();
    void errorChanged();
    void videoSinkChanged();
    // The person answered, or had before.
    void answered(bool granted);
    // Upright.
    void photoTaken(const QByteArray &jpeg);
    // One asked for will not come.
    void photoLost();

private:
    void ask();
    void hold();
    void start();
    void stop();
    void lose();
    void show(QVideoFrame frame);
    void keep(const QByteArray &jpeg);
    void setError(Error error);

    Make m_make;
    QPointer<QVideoSink> m_sink;
    // Runs out when a photo did not come.
    QTimer m_wait;
    Error m_error = NoError;
    bool m_active = false;
    bool m_granted = false;
    bool m_ready = false;
    bool m_waiting = false;
    // Permission requests started: an older one's late answer is ignored.
    int m_asks = 0;
    // Counts the starts: what an earlier camera still sends is dropped.
    int m_run = 0;
    int m_photoRows;
    // The degrees the open camera's sensor is turned in the phone.
    int m_turn = 0;
    PictureLimit m_waitingPictures{CameraHold::MostWaiting};
    // Last: it stops its threads first.
    std::unique_ptr<PhotoCamera> m_camera;
};

} // namespace PhoneCamera
