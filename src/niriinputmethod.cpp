/*
    SPDX-FileCopyrightText: 2026 Plasma Keyboard contributors

    SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "niriinputmethod.h"
#include "logging.h"

#include "inputlisteneritem.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QKeyEvent>

NiriInputMethod::NiriInputMethod(QObject *parent)
    : QVirtualKeyboardAbstractInputMethod(parent)
{
}

QList<QVirtualKeyboardInputEngine::InputMode> NiriInputMethod::inputModes(const QString &locale)
{
    Q_UNUSED(locale)
    return {QVirtualKeyboardInputEngine::InputMode::Latin};
}

bool NiriInputMethod::setInputMode(const QString &locale, QVirtualKeyboardInputEngine::InputMode inputMode)
{
    Q_UNUSED(locale)
    Q_UNUSED(inputMode)
    return true;
}

bool NiriInputMethod::setTextCase(QVirtualKeyboardInputEngine::TextCase textCase)
{
    m_textCase = textCase;
    return true;
}

bool NiriInputMethod::keyEvent(Qt::Key key, const QString &text, Qt::KeyboardModifiers modifiers)
{
    Q_UNUSED(m_textCase)
    QObject *item = QGuiApplication::focusObject();
    if (!item) {
        qCWarning(PlasmaKeyboard) << "niri input method: no focus object for key" << key;
        return false;
    }

    // Without an input context Qt Virtual Keyboard cannot read the input
    // item's ImhNoAutoUppercase hint, so its uppercase state stays on at the
    // start of typing and tags Enter with ShiftModifier. The other Enter paths
    // in the app (gamepad, voice panel) send a plain Enter; keep them equal.
    if (key == Qt::Key_Return || key == Qt::Key_Enter)
        modifiers &= ~Qt::ShiftModifier;

    // Deliver the key straight to the application's key sink when it is the
    // focus object. A plain sendEvent() would run the event through Qt
    // Virtual Keyboard's platform input context filter, which turns Return
    // (and the arrow keys) into keyboard-navigation input while the panel is
    // visible (arrowKeyNavigationEnabled): the on-screen Enter key would then
    // activate the highlighted key instead of typing Enter, or be swallowed
    // when nothing is highlighted.
    if (auto *listener = qobject_cast<InputListenerItem *>(item)) {
        listener->sendKeyEvent(key, text, modifiers);
        return true;
    }

    // Any other focus object (a text field in the keyboard's own UI, say)
    // takes the key as a normal QKeyEvent pair.
    QKeyEvent press(QEvent::KeyPress, key, modifiers, text);
    QCoreApplication::sendEvent(item, &press);
    QKeyEvent release(QEvent::KeyRelease, key, modifiers, text);
    QCoreApplication::sendEvent(item, &release);
    return true;
}
