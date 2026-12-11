// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "PageLinks.h"

#include <QUrl>

#include <cmath>

QVector<PageLink> PageLinks::read(const QByteArray &lines, int page, const DocumentInfo &info)
{
    QVector<PageLink> links;
    const QSizeF size = info.pages.value(page);
    if (size.isEmpty())
        return links;
    for (const QByteArray &line : lines.split('\n')) {
        const QList<QByteArray> fields = line.split('\t');
        if (fields.size() < 7)
            continue;
        PageLink link;
        link.area = QRectF(fields.at(0).toDouble() / size.width(), fields.at(1).toDouble() / size.height(),
                           fields.at(2).toDouble() / size.width(), fields.at(3).toDouble() / size.height());
        const int target = fields.at(4).toInt();
        if (target >= 0 && target < info.pages.size())
            link.place = target + info.partOf(target, fields.at(5).toDouble());
        else
            link.address = address(QString::fromUtf8(fields.at(6)));
        if (link.isValid())
            links.append(link);
    }
    return links;
}

PageLink PageLinks::at(const QVector<PageLink> &links, const QPointF &point, double reach, const QSizeF &pageSize)
{
    PageLink best;
    if (pageSize.isEmpty())
        return best;
    const double ratio = pageSize.height() / pageSize.width();
    double nearest = reach;
    for (const PageLink &link : links) {
        const double x = qMax(0.0, qMax(link.area.left() - point.x(), point.x() - link.area.right()));
        const double y = qMax(0.0, qMax(link.area.top() - point.y(), point.y() - link.area.bottom())) * ratio;
        const double distance = std::hypot(x, y);
        // Of those that lie on each other the last one is on top
        if (distance <= nearest) {
            nearest = distance;
            best = link;
        }
    }
    return best;
}

QString PageLinks::address(const QString &text)
{
    QString address = text.trimmed();
    // Found in the text, they may have the end of a sentence with them
    while (!address.isEmpty() && QStringLiteral(".,;:!?\"'>").contains(address.right(1)))
        address.chop(1);
    if (address.endsWith(QLatin1Char(')')) && !address.contains(QLatin1Char('(')))
        address.chop(1);
    if (address.startsWith(QLatin1String("www."), Qt::CaseInsensitive))
        address.prepend(QLatin1String("http://"));
    const QUrl url(address);
    const QString scheme = url.scheme();
    const bool web = (scheme == QLatin1String("http") || scheme == QLatin1String("https")) && !url.host().isEmpty();
    const bool mail = scheme == QLatin1String("mailto") && !url.path().isEmpty();
    return web || mail ? QString::fromLatin1(url.toEncoded()) : QString();
}
