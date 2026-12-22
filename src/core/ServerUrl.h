// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// What the user typed as a Nextcloud server, as an address, and the addresses below it.

#pragma once

#include <QString>
#include <QUrl>

namespace ServerUrl
{
    // "cloud.example.com/" -> "https://cloud.example.com". Invalid when it can't be a server's
    // address.
    QUrl normalize(const QString &input);
    // The server's address + "/remote.php/dav/files/..." (the path may carry a "?query")
    QUrl endpoint(const QUrl &server, const QString &path);
    // https, or http to this phone itself (for the tests): what a login may use
    bool isSafe(const QUrl &url);
}
