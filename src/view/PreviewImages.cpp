// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "PreviewImages.h"

#include <QHash>
#include <QMutex>
#include <QMutexLocker>

namespace
{
    QMutex g_mutex;
    QHash<QString, QHash<int, QImage>> g_images;
}

PreviewImages::PreviewImages()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage PreviewImages::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QStringList parts = id.split(QLatin1Char('/'));
    QImage image;
    if (parts.size() >= 2) {
        QMutexLocker lock(&g_mutex);
        image = g_images.value(parts.at(0)).value(parts.at(1).toInt());
    }
    if (!image.isNull() && requestedSize.isValid() && requestedSize != image.size())
        image = image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (size)
        *size = image.size();
    return image;
}

void PreviewImages::put(const QString &kind, int number, const QImage &image)
{
    QMutexLocker lock(&g_mutex);
    g_images[kind].insert(number, image);
}

void PreviewImages::forget(const QString &kind, int below)
{
    QMutexLocker lock(&g_mutex);
    QHash<int, QImage> &images = g_images[kind];
    for (auto i = images.begin(); i != images.end();) {
        if (i.key() < below)
            i = images.erase(i);
        else
            ++i;
    }
}

void PreviewImages::clear(const QString &kind)
{
    QMutexLocker lock(&g_mutex);
    g_images.remove(kind);
}
