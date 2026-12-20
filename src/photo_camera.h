#pragma once

#include <QByteArray>
#include <QVideoFrame>
#include <functional>
#include <memory>

namespace PhoneCamera {

// The main back camera: pictures for the screen, and a JPEG when asked. Two kinds behind one face:
//
//   Android         camera2 (photo_camera_android.cpp). Qt Multimedia's camera asks for three
//                   streams at once, one of them of 12 MP, and opens the front camera too; that took
//                   so much memory that the system ended the app (Pixel 4, 20.12.2026).
//   Linux, others   Qt Multimedia (photo_camera_qt.cpp)
class PhotoCamera
{
public:
    // On any thread.
    struct Events {
        // Its rotation holds how the sensor is turned in the phone.
        std::function<void(QVideoFrame)> picture;
        std::function<void(QByteArray jpeg)> photo;
        // The system took the camera, or it does not start or takes no photo.
        std::function<void()> lost;
    };
    // The least heights wanted, if the camera has them.
    struct Rows {
        int picture = 0;
        int photo = 0;
    };

    static std::unique_ptr<PhotoCamera> make();
    // A camera to use.
    static bool available();
    virtual ~PhotoCamera() = default;

    // False without a camera. Nothing more comes once this object is gone.
    virtual bool open(Rows rows, Events events) = 0;
    // A photo with the picture turned by `turn` degrees to stand upright.
    virtual void shoot(int turn) = 0;
};

} // namespace PhoneCamera
