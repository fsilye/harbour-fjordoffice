// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "RecentFiles.h"
#include "DocumentInfo.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <cmath>

namespace
{
    // One name for each file, however it was reached
    QString realPath(const QString &path)
    {
        const QString real = QFileInfo(path).canonicalFilePath();
        return real.isEmpty() ? QDir::cleanPath(path) : real;
    }

    QString kindName(const QString &path)
    {
        switch (DocumentInfo::kindOf(path)) {
        case DocumentInfo::Text: return QStringLiteral("text");
        case DocumentInfo::Spreadsheet: return QStringLiteral("spreadsheet");
        case DocumentInfo::Presentation: return QStringLiteral("presentation");
        case DocumentInfo::Pdf:
            return path.endsWith(QLatin1String(".pdf"), Qt::CaseInsensitive) ? QStringLiteral("pdf") : QStringLiteral("pages");
        case DocumentInfo::Unknown: break;
        }
        return QString();
    }

    bool isPlace(double place)
    {
        return std::isfinite(place) && place >= 0;
    }
}

RecentFiles::RecentFiles(const QString &storeFile, QObject *parent)
    : QAbstractListModel(parent)
    , m_storeFile(storeFile)
{
    load();
}

int RecentFiles::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_files.size();
}

QVariant RecentFiles::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_files.size())
        return QVariant();
    const File &file = m_files.at(index.row());
    switch (role) {
    case PathRole: return file.path;
    case NameRole: return QFileInfo(file.path).fileName();
    case FolderRole: return folderOf(file.path);
    case KindRole: return kindName(file.path);
    case OpenedRole: return file.opened;
    case MissingRole: return file.missing;
    }
    return QVariant();
}

QHash<int, QByteArray> RecentFiles::roleNames() const
{
    return {
        {PathRole, "path"},
        {NameRole, "name"},
        {FolderRole, "folder"},
        {KindRole, "kind"},
        {OpenedRole, "opened"},
        {MissingRole, "missing"}
    };
}

void RecentFiles::add(const QString &path)
{
    const QString real = realPath(path);
    const int row = rowOf(real);
    if (row < 0) {
        beginInsertRows(QModelIndex(), 0, 0);
        m_files.prepend(File());
        m_files.first().path = real;
        endInsertRows();
    } else if (row > 0) {
        beginMoveRows(QModelIndex(), row, row, QModelIndex(), 0);
        m_files.move(row, 0);
        endMoveRows();
    }
    m_files.first().opened = QDateTime::currentDateTimeUtc();
    m_files.first().missing = false;
    emit dataChanged(index(0), index(0));
    if (m_files.size() > Limit) {
        beginRemoveRows(QModelIndex(), Limit, m_files.size() - 1);
        m_files.resize(Limit);
        endRemoveRows();
    }
    save();
    emit countChanged();
}

void RecentFiles::remove(const QString &path)
{
    const int row = rowOf(path);
    if (row < 0)
        return;
    beginRemoveRows(QModelIndex(), row, row);
    m_files.remove(row);
    endRemoveRows();
    save();
    emit countChanged();
}

void RecentFiles::clear()
{
    if (m_files.isEmpty())
        return;
    beginResetModel();
    m_files.clear();
    endResetModel();
    save();
    emit countChanged();
}

void RecentFiles::refresh()
{
    for (int row = 0; row < m_files.size(); ++row) {
        const bool missing = !QFileInfo(m_files.at(row).path).isFile();
        if (missing == m_files.at(row).missing)
            continue;
        m_files[row].missing = missing;
        emit dataChanged(index(row), index(row), {MissingRole});
    }
}

double RecentFiles::place(const QString &path) const
{
    const int row = rowOf(realPath(path));
    return row < 0 ? 0 : m_files.at(row).place;
}

void RecentFiles::setPlace(const QString &path, double place)
{
    const int row = rowOf(realPath(path));
    if (row < 0 || !isPlace(place) || m_files.at(row).place == place)
        return;
    m_files[row].place = place;
    save();
}

int RecentFiles::encoding(const QString &path) const
{
    const int row = rowOf(realPath(path));
    return row < 0 ? -1 : m_files.at(row).text.encoding;
}

int RecentFiles::delimiter(const QString &path) const
{
    const int row = rowOf(realPath(path));
    return row < 0 ? -1 : m_files.at(row).text.delimiter;
}

void RecentFiles::setTextOptions(const QString &path, int encoding, int delimiter)
{
    const int row = rowOf(realPath(path));
    TextOptions text;
    text.encoding = encoding;
    text.delimiter = delimiter;
    if (row < 0 || !text.isValid() || m_files.at(row).text == text)
        return;
    m_files[row].text = text;
    save();
}

QString RecentFiles::folderOf(const QString &path)
{
    const QString folder = QFileInfo(path).path();
    const QString home = QDir::homePath() + QLatin1Char('/');
    if (folder.startsWith(home))
        return folder.mid(home.size());
    // /run/media/<user>/<card>/...
    const QString cards = QStringLiteral("/run/media/");
    const int card = folder.startsWith(cards) ? folder.indexOf(QLatin1Char('/'), cards.size()) : -1;
    return card > 0 ? folder.mid(card + 1) : folder;
}

int RecentFiles::rowOf(const QString &path) const
{
    for (int row = 0; row < m_files.size(); ++row) {
        if (m_files.at(row).path == path)
            return row;
    }
    return -1;
}

void RecentFiles::load()
{
    QFile store(m_storeFile);
    if (!store.open(QIODevice::ReadOnly))
        return;
    for (const QJsonValue &value : QJsonDocument::fromJson(store.readAll()).array()) {
        const QJsonObject entry = value.toObject();
        File file;
        file.path = entry.value(QStringLiteral("path")).toString();
        file.opened = QDateTime::fromString(entry.value(QStringLiteral("opened")).toString(), Qt::ISODate);
        file.place = entry.value(QStringLiteral("place")).toDouble();
        if (!QDir::isAbsolutePath(file.path) || rowOf(file.path) >= 0 || m_files.size() == Limit)
            continue;
        if (!isPlace(file.place))
            file.place = 0;
        file.text.encoding = entry.value(QStringLiteral("encoding")).toInt(-1);
        file.text.delimiter = entry.value(QStringLiteral("delimiter")).toInt(-1);
        if (!file.text.isValid())
            file.text = TextOptions();
        m_files.append(file);
    }
    refresh();
}

void RecentFiles::save() const
{
    QJsonArray entries;
    for (const File &file : m_files) {
        QJsonObject entry;
        entry.insert(QStringLiteral("path"), file.path);
        entry.insert(QStringLiteral("opened"), file.opened.toString(Qt::ISODate));
        entry.insert(QStringLiteral("place"), file.place);
        if (!(file.text == TextOptions())) {
            entry.insert(QStringLiteral("encoding"), file.text.encoding);
            entry.insert(QStringLiteral("delimiter"), file.text.delimiter);
        }
        entries.append(entry);
    }
    QDir().mkpath(QFileInfo(m_storeFile).path());
    QSaveFile store(m_storeFile);
    if (!store.open(QIODevice::WriteOnly) || store.write(QJsonDocument(entries).toJson()) < 0 || !store.commit())
        qWarning() << "The list of recent files wasn't saved:" << store.errorString();
}
