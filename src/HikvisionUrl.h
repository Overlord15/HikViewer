#pragma once
#include <QString>
#include <QUrl>

namespace Hik {

// Hikvision channel numbering:  <camera><stream>
//   camera 1 -> 101 (main / HD)   102 (sub)
//   camera 2 -> 201 (main / HD)   202 (sub)
//   camera 10 -> 1001 / 1002 ...
inline int channelId(int camera, bool mainStream)
{
    return camera * 100 + (mainStream ? 1 : 2);
}

inline QUrl rtspUrl(const QString &host, int port, const QString &user,
                    const QString &pass, int camera, bool mainStream)
{
    QUrl u;
    u.setScheme(QStringLiteral("rtsp"));
    u.setHost(host.trimmed());
    u.setPort(port);
    // DecodedMode => special characters (@ : / # ...) are percent-encoded for us
    u.setUserName(user, QUrl::DecodedMode);
    u.setPassword(pass, QUrl::DecodedMode);
    u.setPath(QStringLiteral("/Streaming/Channels/%1").arg(channelId(camera, mainStream)));
    return u;
}

} // namespace Hik
