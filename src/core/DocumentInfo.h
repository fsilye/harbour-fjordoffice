// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// What the app knows about an open document.

#pragma once

#include "TextOptions.h"

#include <QByteArray>
#include <QMetaType>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QVector>

struct DocumentInfo
{
    enum Kind {
        Unknown,
        Text,
        Spreadsheet,
        Presentation,
        Pdf
    };

    struct Sheet {
        QString name;
        int index; // among all of them, hidden ones too: the engine's number for it
    };

    // An entry of the contents list
    struct Entry {
        QString title;
        int level = 1; // the highest
        double place = 0; // the page from 0, plus how far down it as a part of its height
    };

    int pageCount = 0;         // sheets that aren't hidden, for a spreadsheet
    QVector<QSizeF> pages;     // the size of each page or slide, in mm; none for a spreadsheet
    bool finished = false;     // a PDF, XPS or DjVu file: its pages are as they are
    bool pdfEditor = false;    // a PDF in sdkjs' PDF editor, which can be annotated and changed
    bool layoutPending = false; // pages are still being laid out, and pageCount grows
    // Only for a spreadsheet: those that aren't hidden, and the one the engine shows, a place in that
    // list (-1: a hidden one)
    QVector<Sheet> sheets;
    int sheet = -1;
    // Of the sheet shown: where each column and row starts and, last, where the last one ends, in mm
    QVector<double> columns;
    QVector<double> rows;
    // Only when finished
    QVector<Entry> contents;
    int frozenColumns = 0; // these stay in place when the sheet is scrolled
    int frozenRows = 0;

    TextOptions text; // what was used, only for a text file

    bool isSpreadsheet() const { return !sheets.isEmpty(); }

    static Kind kindOf(const QString &fileName);
    // "*.docx" and so on, of every kind
    static QStringList namePatterns();

    // From a JSON list of widths and heights
    void readPages(const QByteArray &json);
    // Takes what it needs of the engine's state (eoEngine.getState(), JSON). Returns false, and
    // changes nothing, if that isn't a state. changedPages, if given: adds those to draw again.
    // The engine leaves out columns and rows when they are as the last time; they are empty then.
    bool readState(const QByteArray &json, QVector<int> *changedPages = nullptr);
    // From JSON: an object with both, or anything else for none
    void readTextOptions(const QByteArray &json);
    // From fo_contents() (engine_api.h); the pages must be there already
    void readContents(const QByteArray &lines);
    // How far down a page that is, as a part of its height
    double partOf(int page, double mm) const;
};

inline bool operator==(const DocumentInfo::Sheet &a, const DocumentInfo::Sheet &b)
{
    return a.index == b.index && a.name == b.name;
}

inline bool operator==(const DocumentInfo::Entry &a, const DocumentInfo::Entry &b)
{
    return a.title == b.title && a.level == b.level && a.place == b.place;
}

inline bool operator==(const DocumentInfo &a, const DocumentInfo &b)
{
    return a.pageCount == b.pageCount && a.pages == b.pages && a.layoutPending == b.layoutPending
            && a.sheets == b.sheets && a.sheet == b.sheet && a.columns == b.columns && a.rows == b.rows
            && a.frozenColumns == b.frozenColumns && a.frozenRows == b.frozenRows
            && a.finished == b.finished && a.pdfEditor == b.pdfEditor && a.contents == b.contents && a.text == b.text;
}

inline bool operator!=(const DocumentInfo &a, const DocumentInfo &b)
{
    return !(a == b);
}

Q_DECLARE_METATYPE(DocumentInfo)
