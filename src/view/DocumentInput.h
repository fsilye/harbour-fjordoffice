// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// Takes the keyboard's text for the open document, while editing: give it the focus and show the
// keyboard. The keyboard composes a word (its suggestions), finishes it, replaces text before the
// cursor, and sends keys; each goes to the document in the order it came. The keyboard sees the
// text of the paragraph around the cursor, for capitals and suggestions.

#pragma once

#include "engine/DocumentController.h"

#include <QPointer>
#include <QQuickItem>

class DocumentInput : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(DocumentController *document READ document WRITE setDocument NOTIFY documentChanged)
    // Where the cursor is, in this item
    Q_PROPERTY(QRectF cursorRectangle READ cursorRectangle WRITE setCursorRectangle NOTIFY cursorRectangleChanged)
    // Editing, with a cursor or a selection
    Q_PROPERTY(bool accepting READ accepting NOTIFY acceptingChanged)
    Q_PROPERTY(QString composing READ composing NOTIFY composingChanged)

public:
    explicit DocumentInput(QQuickItem *parent = nullptr);

    DocumentController *document() const { return m_document; }
    void setDocument(DocumentController *document);
    QRectF cursorRectangle() const { return m_cursorRectangle; }
    void setCursorRectangle(const QRectF &rectangle);
    bool accepting() const;
    // The word the keyboard is still composing
    QString composing() const { return m_composing; }

    // Before the cursor is put somewhere else: the keyboard is done with its word, which stays
    Q_INVOKABLE void finishWord();

    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

signals:
    void documentChanged();
    void cursorRectangleChanged();
    void acceptingChanged();
    void composingChanged();
    // Text or a key went to the document
    void typed();

protected:
    void inputMethodEvent(QInputMethodEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void onSelectionChanged();
    void setComposing(const QString &composing);

    QPointer<DocumentController> m_document;
    QRectF m_cursorRectangle;
    bool m_accepting = false;
    QString m_composing;
};
