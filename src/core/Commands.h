// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Everything the ribbon can do, in one list: where each command stands, how it looks, what it asks
// of the engine, and which part of the format it shows. The ribbon, the row above the keyboard and
// the tests are made from it, so a new command is a line here, its icon and its translations.

#pragma once

#include "DocumentInfo.h"
#include "TextSelection.h"

#include <QString>
#include <QVariant>
#include <QVector>

struct Command
{
    enum Type {
        Action, // does it, without a value
        Toggle, // on or off
        Choice, // one of several values, a text or a number, which the ribbon lists
        Stepper, // a number, up and down
        Color, // "RRGGBB", "theme:N" (the Nth of the document's own colours), or "" for none
        Page // opens a page of its own: a picture, a photo, a link's address; or needs the view (a PDF's
             // text box). Only Link runs, with its text
    };
    // What there has to be, beside a cursor or a selection
    enum Needs {
        Nothing,
        Selection,
        NumberedList,
        CopiedFormat,
        InTable,
        MergeableCells, // selected
        SplittableCell,
        PictureSelected,
        InLink,
        InHeaderFooter,
        InBody, // not in a header or footer, nor in a note
        InNote,
        AnnotationSelected, // in a PDF
        EmptyRequiredField, // a PDF's form has one
        SeveralSlides, // a presentation has more than one
        NotFirstSlide, // the current one
        NotLastSlide
    };

    const char *name;
    const char *tab;
    const char *group; // in English, for translation; as text
    Type type;
    const char *text;
    const char *icon; // qml/icons/<icon>.png; "" for its text
    int columns; // of the ribbon's eight
    TextEdit::Property property;
    const char *state; // the value in DocumentController.format that it shows; "" for none
    // For a toggle that is one of several values: the format's value that counts as on. For an
    // action, whether it is more or less (Indent)
    int stateValue = -1000;
    // What a toggle or an action sends instead of on and off
    double number = 0;
    double offNumber = 0;
    // What a toggle sends for on, or an action always
    const char *option = "";
    const char *offOption = "";
    Needs needs = Nothing;

    bool plain() const { return stateValue == -1000; } // on and off, as they are

    // Whether it is there for a kind of document (DocumentInfo::Kind): a presentation has the
    // tab Slides and fewer of the others, a text document all but those
    bool isFor(int kind) const;

    static const QVector<Command> &all();
    static const Command *find(const QString &name);

    // What to ask the engine for: value is what its type takes. False if it isn't, or if the
    // command isn't possible now
    bool edit(const QVariant &value, TextEdit *edit) const;
};
