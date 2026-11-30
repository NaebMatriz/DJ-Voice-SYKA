#pragma once

#include "capture/CaptureSource.h"

#include <QVector>

#include <memory>

namespace djv {

/// Lists loopback/render devices available for capture.
QVector<CaptureDeviceInfo> listCaptureDevices(QString* error = nullptr);

/// Lists top-level windows whose audio can be captured on its own.
/// Empty on platforms without per-application loopback.
QVector<CaptureDeviceInfo> listCaptureWindows(QString* error = nullptr);

/// Builds the source id used for per-window capture.
inline QString windowSourceId(qint64 processId)
{
    return QStringLiteral("window:%1").arg(processId);
}

/// True when `sourceId` asks for per-window (per-process) capture.
inline bool isWindowSourceId(const QString& sourceId)
{
    return sourceId.startsWith(QStringLiteral("window:"));
}

/// Process id encoded in a per-window source id, or 0.
inline qint64 processIdFromSourceId(const QString& sourceId)
{
    if (!isWindowSourceId(sourceId))
        return 0;
    bool ok = false;
    const qint64 pid = sourceId.mid(7).toLongLong(&ok);
    return ok ? pid : 0;
}

/// Creates a capture source for `deviceId`. An empty id selects the default
/// output device, a "window:<pid>" id captures only that application's audio.
/// Returns nullptr and fills `error` when the source cannot be used on this
/// platform.
std::unique_ptr<CaptureSource> createCaptureSource(const QString& deviceId,
                                                   QString* error = nullptr);

/// True when the build runs on top of the real Windows WASAPI backend.
bool captureBackendIsNative();

QString captureBackendName();

} // namespace djv
