// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Pictures of choices, such as table styles, as the engine drew them (DocumentController.previews):
// "image://previews/<kind>/<number>/<round>" in QML. A new round of the same kind replaces the
// pictures of the one before; the number in the address keeps QML from showing an old one.

#pragma once

#include <QQuickImageProvider>

class PreviewImages : public QQuickImageProvider
{
public:
    PreviewImages();

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

    // From any thread
    static void put(const QString &kind, int number, const QImage &image);
    static void clear(const QString &kind);
    // Of the rounds before: numbers below that
    static void forget(const QString &kind, int below);
};
