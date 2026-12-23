// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Copies of unsaved work, in a folder of the app's own: one for each document, written while it is
// edited and when the app goes to the background. A copy goes when its document is saved, or
// when the user doesn't want it; one that is still there after the app was killed is offered.

#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

class Recovery
{
public:
    struct Copy
    {
        QString path; // the document's
        QString copy; // the file with the work
        QDateTime time;
        bool isValid() const { return !copy.isEmpty(); }
    };

    explicit Recovery(const QString &folder);

    // Where the copy of that document is written: then remember() it
    QString copyFor(const QString &path) const;
    // The copy is there; says which document it is for
    bool remember(const QString &path) const;
    // The copy of that document, if there is one
    Copy find(const QString &path) const;
    // All of them, the newest first
    QVector<Copy> all() const;
    void forget(const QString &path) const;

    // The format of that document's copy: PDF for a PDF (the PDF editor's), pptx for a presentation,
    // docx for the others
    static QString formatFor(const QString &path);

private:
    QString baseFor(const QString &path) const;

    QString m_folder;
};
