#include "camera_app.h"

#include "camera_hold.h"

#include <QCoreApplication>
#include <QJniObject>

namespace PhoneCamera::CameraApp {

Place place()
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

} // namespace PhoneCamera::CameraApp
