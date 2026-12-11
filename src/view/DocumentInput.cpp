// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

#include "DocumentInput.h"

#include <QGuiApplication>
#include <QInputMethod>
#include <QInputMethodEvent>
#include <QKeyEvent>

DocumentInput::DocumentInput(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemAcceptsInputMethod);
}

void DocumentInput::setDocument(DocumentController *document)
{
    if (document == m_document)
        return;
    if (m_document)
        disconnect(m_document, nullptr, this, nullptr);
    m_document = document;
    if (document) {
        connect(document, &DocumentController::selectionChanged, this, &DocumentInput::onSelectionChanged);
        connect(document, &DocumentController::editingChanged, this, &DocumentInput::onSelectionChanged);
        connect(document, &DocumentController::changed, this, &DocumentInput::onSelectionChanged);
    }
    onSelectionChanged();
    emit documentChanged();
}

void DocumentInput::setCursorRectangle(const QRectF &rectangle)
{
    if (rectangle == m_cursorRectangle)
        return;
    m_cursorRectangle = rectangle;
    if (hasActiveFocus())
        QGuiApplication::inputMethod()->update(Qt::ImCursorRectangle);
    emit cursorRectangleChanged();
}

bool DocumentInput::accepting() const
{
    return m_document && m_document->editing() && (m_document->hasCursor() || m_document->hasSelection());
}

void DocumentInput::onSelectionChanged()
{
    const bool accepting = this->accepting();
    if (!accepting)
        setComposing(QString());
    if (hasActiveFocus())
        QGuiApplication::inputMethod()->update(Qt::ImQueryInput | Qt::ImEnabled);
    if (accepting != m_accepting) {
        m_accepting = accepting;
        emit acceptingChanged();
    }
}

void DocumentInput::setComposing(const QString &composing)
{
    if (composing == m_composing)
        return;
    m_composing = composing;
    emit composingChanged();
}

void DocumentInput::finishWord()
{
    if (m_composing.isEmpty())
        return;
    // As Qt's text fields. The keyboard may send the word as done, then it is the same as in the
    // document. If it doesn't, the engine finishes it with the next thing it does
    QGuiApplication::inputMethod()->commit();
    setComposing(QString());
    QGuiApplication::inputMethod()->reset();
}

QVariant DocumentInput::inputMethodQuery(Qt::InputMethodQuery query) const
{
    const TextSelection *selection = m_document ? &m_document->selection() : nullptr;
    switch (query) {
    case Qt::ImEnabled:
        return accepting();
    case Qt::ImHints:
        return int(Qt::ImhNone);
    case Qt::ImCursorRectangle:
        return m_cursorRectangle;
    case Qt::ImSurroundingText:
        return selection ? selection->before + selection->after : QString();
    case Qt::ImCursorPosition:
    case Qt::ImAnchorPosition:
        return selection ? selection->before.size() : 0;
    case Qt::ImCurrentSelection:
        return QString();
    case Qt::ImEnterKeyType:
        return int(Qt::EnterKeyDefault);
    default:
        return QQuickItem::inputMethodQuery(query);
    }
}

void DocumentInput::inputMethodEvent(QInputMethodEvent *event)
{
    if (!accepting() || !m_document) {
        event->ignore();
        return;
    }
    event->accept();
    TextEdit edit;
    edit.action = TextEdit::Type;
    edit.text = event->commitString();
    edit.compose = event->preeditString();
    edit.replaceStart = event->replacementStart();
    edit.replaceLength = event->replacementLength();
    // The word goes when the keyboard takes it back, or replaces from where it began; a finished
    // word takes its place
    edit.dropComposed = !m_composing.isEmpty() && (edit.replaceLength > 0 || (edit.text.isEmpty() && edit.compose.isEmpty()));
    setComposing(edit.compose);
    if (edit.text.isEmpty() && edit.compose.isEmpty() && !edit.replaceLength && !edit.dropComposed)
        return; // only attributes, or nothing that was composed
    m_document->type(edit);
    emit typed();
}

void DocumentInput::keyPressEvent(QKeyEvent *event)
{
    if (!accepting() || !m_document) {
        event->ignore();
        return;
    }
    const bool shift = event->modifiers() & Qt::ShiftModifier;
    int key = 0;
    switch (event->key()) {
    case Qt::Key_Backspace: key = TextEdit::Backspace; break;
    case Qt::Key_Delete: key = TextEdit::Delete; break;
    case Qt::Key_Return:
    case Qt::Key_Enter: key = TextEdit::Enter; break;
    case Qt::Key_Tab: key = TextEdit::Tab; break;
    case Qt::Key_Left: key = TextEdit::Left; break;
    case Qt::Key_Right: key = TextEdit::Right; break;
    case Qt::Key_Up: key = TextEdit::Up; break;
    case Qt::Key_Down: key = TextEdit::Down; break;
    case Qt::Key_Home: key = TextEdit::Home; break;
    case Qt::Key_End: key = TextEdit::End; break;
    case Qt::Key_PageUp: key = TextEdit::PageUp; break;
    case Qt::Key_PageDown: key = TextEdit::PageDown; break;
    default: break;
    }
    if (key) {
        // The engine finishes the word before a key; the keyboard should know
        if (!m_composing.isEmpty()) {
            setComposing(QString());
            QGuiApplication::inputMethod()->reset();
        }
        m_document->pressKey(key, shift);
        emit typed();
        event->accept();
        return;
    }
    // A keyboard with keys
    const QString text = event->text();
    if (!text.isEmpty() && text.at(0).isPrint() && !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
        TextEdit edit;
        edit.action = TextEdit::Type;
        edit.text = text;
        edit.dropComposed = false;
        m_document->type(edit);
        emit typed();
        event->accept();
        return;
    }
    event->ignore();
}
