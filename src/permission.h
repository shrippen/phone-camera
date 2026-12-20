#pragma once

#include <QCoreApplication>
#include <QObject>
#include <QPermission>
#include <QStringList>
#include <QTimer>
#include <functional>

namespace PhoneCamera {

// What the manifest calls a permission.
inline QStringList permissionNames(const QCameraPermission &)
{
    return {QStringLiteral("android.permission.CAMERA")};
}

inline QStringList permissionNames(const QMicrophonePermission &)
{
    return {QStringLiteral("android.permission.RECORD_AUDIO")};
}

// Both positions: Android lets the person choose only then, and refuses the precise one alone.
inline QStringList permissionNames(const QLocationPermission &)
{
    return {QStringLiteral("android.permission.ACCESS_FINE_LOCATION"),
            QStringLiteral("android.permission.ACCESS_COARSE_LOCATION")};
}

// Puts Android's question on the screen; `done` tells, once the person is back from it, what
// `granted` says then. Past Qt: while an accessibility service (KDE Connect on the owner's phone)
// reads the screen, Qt shows no question and answers "denied", beside a running camera for as long
// as it runs.
void askAndroid(QObject *context, const QStringList &names, std::function<bool()> granted,
                std::function<void(bool)> done);

// Asks for a permission and tells `done` whether it was granted.
template<typename Permission>
void ask(QObject *context, const Permission &permission, std::function<void(bool)> done)
{
    const auto granted = [permission] { return qApp->checkPermission(permission) == Qt::PermissionStatus::Granted; };

    // The answer comes later all the same: the caller opens its page first, as starting a camera
    // blocks.
    if (granted()) {
        QTimer::singleShot(0, context, [done] { done(true); });
        return;
    }

#ifdef Q_OS_ANDROID
    askAndroid(context, permissionNames(permission), granted, done);
#else
    qApp->requestPermission(permission, context,
                            [done](const QPermission &answer) { done(answer.status() == Qt::PermissionStatus::Granted); });
#endif
}

} // namespace PhoneCamera
