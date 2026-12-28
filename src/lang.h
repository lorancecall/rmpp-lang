// rmpp-lang: shared declarations between the language core (lang.cpp) and the Korean keyboard (hangul.cpp).
#pragma once
#include <QtCore/QString>
#include <QtCore/QStringList>

class QQuickItem;
class QObject;

namespace rmpplang {

// Languages: en and latin are built in; all others are add-ons (/home/root/.local/share/rmpp-lang/languages/<code>/).
bool languageEnabled(const QString &code);
bool keyboardEnabled(const QString &code);     // enabled, has an input method, keyboard.<code> not 0

// Input language of physical keyboards: Ctrl+Space / right Alt cycle through "en" + the enabled languages with
// a keyboard, in priority order. With only Korean on this is the Korean/English toggle.
QStringList inputCycle();
QString currentInput();
void setInput(const QString &code);
void cycleInput();
QString inputLabel();                            // the add-on's label ("한") or the code ("EN", "RU")
QString inputChoice(const QString &code);        // chosen input method ("" = none)
bool oldLetters(const QString &code);            // old Hangul letters on (palette, long press, swipe)
QString inputMethod(const QString &code);        // layout | compose:<name> | none
QString screenLayoutFor(const QString &code);    // on-screen layout id of a language ("" = none)
QString inputForScreenLayout(const QString &layout);

// The on-screen keyboard reads a layout once, when its language is set: after a language's layouts changed
// (keyboards@<method>), show it again if it is on screen (hangul.cpp).
void reloadScreenLayout(const QStringList &layouts);

// Hangul composition (hangul.cpp), used by add-ons with input=compose:hangul: started once at startup.
void hangulInit();
QObject *hangulState();                  // the keyboard state the QML binds to (hangul.cpp)
QQuickItem *keyboardBar();               // bar over keyboards without the format bar (hangul.cpp)

// Conversion (hanja.cpp): an add-on's convert= kind ("hanja", "" = none) and the absolute path of its convert_dict.
QString convertKind(const QString &code);
QString convertDict(const QString &code);
QString convertMap(const QString &code);
QString convertSimplify(const QString &code);     // Traditional -> Simplified table ("" = none)          // Hangul -> reading table (kana, pinyin); "" = none
void hanjaInit();
QObject *hanjaState();                   // the conversion state the QML binds to (hanja.cpp)
bool tracing();                                   // `rmpp-lang probe trace on` (debug logs)

} // namespace rmpplang
