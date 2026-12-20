#include "camera_app.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace PhoneCamera::CameraApp {

#ifdef Q_OS_ANDROID

CameraHold::Place place()
{
    const QJniObject info("android/app/ActivityManager$RunningAppProcessInfo");
    QJniObject::callStaticMethod<void>("android/app/ActivityManager", "getMyMemoryState",
                                       "(Landroid/app/ActivityManager$RunningAppProcessInfo;)V", info.object());

    return CameraHold::place(info.getField<jint>("importance"));
}

void keep(Display display)
{
    static constexpr jint kFlagKeepScreenOn = 0x80;     // WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([display] {
        const QJniObject activity = QNativeInterface::QAndroidApplication::context();
        const QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (window.isValid()) {
            window.callMethod<void>(display == Display::StaysOn ? "addFlags" : "clearFlags", "(I)V", kFlagKeepScreenOn);
        }
    });
}

#else

CameraHold::Place place()
{
    return CameraHold::Place::Front;
}

void keep(Display) { }

#endif

} // namespace PhoneCamera::CameraApp
