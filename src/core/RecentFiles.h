// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The documents opened last, the newest first, and the place each was left at (QML: "recentFiles").
// Kept in a file of the app's own; the documents themselves are never touched.

#pragma once

#include "TextOptions.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QVector>

class RecentFiles : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role {
        PathRole = Qt::UserRole + 1,
        NameRole,
        FolderRole, // as it is shown: without the home folder
        KindRole, // as in DocumentIcon
        OpenedRole,
        MissingRole // it can't be found now; a memory card may come back
    };

    static const int Limit = 50;

    explicit RecentFiles(const QString &storeFile, QObject *parent = nullptr);

    int count() const { return m_files.size(); }
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Was opened now: puts it first
    Q_INVOKABLE void add(const QString &path);
    Q_INVOKABLE void remove(const QString &path);
    Q_INVOKABLE void clear();
    // Looks again which files are there
    Q_INVOKABLE void refresh();

    // As in DocumentView.placeAt().y: the page, from 0, and the part down it. 0 if not known
    Q_INVOKABLE double place(const QString &path) const;
    // Does nothing for a file that isn't in the list
    Q_INVOKABLE void setPlace(const QString &path, double place);

    // How to read a text file, as the user chose it (TextOptions.h); -1 to guess
    Q_INVOKABLE int encoding(const QString &path) const;
    Q_INVOKABLE int delimiter(const QString &path) const;
    Q_INVOKABLE void setTextOptions(const QString &path, int encoding, int delimiter);

    static QString folderOf(const QString &path);

signals:
    void countChanged();

private:
    struct File
    {
        QString path;
        QDateTime opened;
        double place = 0;
        TextOptions text;
        bool missing = false;
    };

    int rowOf(const QString &path) const;
    void load();
    void save() const;

    QString m_storeFile;
    QVector<File> m_files;
};
