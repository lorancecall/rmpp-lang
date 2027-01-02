// rmpp-lang Korean keyboard: Hangul (2-beolsik) composition for the on-screen keyboard and physical keyboards.
// Part of librmpp-lang.so (loaded into xochitl with LD_PRELOAD); active while the input language's add-on says
// input=compose:hangul (languages/ko). Its on-screen layout ko_KR comes from the add-on's ko.rcc. This file
// rewrites single-jamo commits into composed syllables.
#include "lang.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QObject>
#include <QtCore/QResource>
#include <QtCore/QString>
#include <QtCore/QVariant>
#include <QtCore/QDebug>
#include <QtGui/QGuiApplication>
#include <QtGui/QInputMethodEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QInputMethod>
#include <QtCore/QDateTime>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtCore/QMetaMethod>
#include <QtGui/QWindow>
#include <QtQml/QQmlComponent>
#include <QtQml/QQmlContext>
#include <QtQml/QQmlPropertyMap>
#include <QtQml/QQmlEngine>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace {

const char16_t CHO[]  = u"ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ";        // 19
const char16_t JUNG[] = u"ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ";   // 21
const char16_t JONG[] = u" ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ"; // 28, [0] = none

int indexIn(const char16_t *tab, int n, char16_t c) {
    for (int i = 0; i < n; ++i) if (tab[i] == c) return i;
    return -1;
}

// Old Hangul (옛한글), typed from the format bar's palette with the Korean "old" input method: archaic letters
// as compatibility jamo (initial, final) or conjoining initials (clusters, Mandarin sibilants), archaic vowels.
// A syllable with any of them is written as conjoining jamo (U+1100 L, U+1161 V, U+11A8 T), which fonts with
// the ljmo / vjmo / tjmo features (the OS's Noto Sans KR) draw as one syllable; modern syllables stay precomposed.
struct OldConsonant { char16_t compat, initial, final; };
const OldConsonant OLD_CONSONANTS[] = {
    {u'ㅿ', 0x1140, 0x11EB}, {u'ㆆ', 0x1159, 0x11F9}, {u'ㆁ', 0x114C, 0x11F0}, {u'ㅸ', 0x112B, 0x11E6},
    {u'ㅱ', 0x111D, 0x11E2}, {u'ㆄ', 0x1157, 0x11F4}, {u'ㆅ', 0x1158, 0}, {u'ㅹ', 0x112C, 0},
};
const OldConsonant *oldConsonant(char16_t c) {
    for (const auto &o : OLD_CONSONANTS) if (o.compat == c) return &o;
    return nullptr;
}
bool isConjoiningInitial(char16_t c) { return (c >= 0x1100 && c <= 0x115E) || (c >= 0xA960 && c <= 0xA97C); }
bool isOldVowel(char16_t c) { return c == u'ㆍ' || c == u'ㆎ' || c == 0x11A2; }   // ㆍ, ㆎ, ᆢ

bool isVowel(char16_t c) { return (c >= 0x314F && c <= 0x3163) || isOldVowel(c); }
bool isConsonant(char16_t c) { return (c >= 0x3131 && c <= 0x314E) || oldConsonant(c) || isConjoiningInitial(c); }
bool isJamo(char16_t c) { return isVowel(c) || isConsonant(c); }

// Initial clusters typed letter by letter (Korean Old Hangul only): ㅂ ㅈ -> ᄧ, ㅂ ㅅ ㄱ -> ᄢ, ㅅ ㄱ -> ᄭ ... They form
// only while the block has no vowel yet (start of a word, or after a syllable with a final), so 갑자 stays 갑자.
bool clustersOn();
struct Cluster { const char16_t *seq; char16_t initial; };
const Cluster CLUSTERS[] = {   // longest first; doubled modern letters stay modern (ㄲ ㄸ ㅃ ㅆ ㅉ)
    {u"ㅂㅅㄱ", 0x1122}, {u"ㅂㅅㄷ", 0x1123}, {u"ㅂㅅㅂ", 0x1124}, {u"ㅂㅅㅅ", 0x1125}, {u"ㅂㅅㅈ", 0x1126},
    {u"ㅅㅂㄱ", 0x1133}, {u"ㅅㅅㅅ", 0x1134},
    {u"ㄱㄱ", u'ㄲ'}, {u"ㄷㄷ", u'ㄸ'}, {u"ㅂㅂ", u'ㅃ'}, {u"ㅅㅅ", u'ㅆ'}, {u"ㅈㅈ", u'ㅉ'},
    {u"ㄴㄱ", 0x1113}, {u"ㄴㄴ", 0x1114}, {u"ㄴㄷ", 0x1115}, {u"ㄴㅂ", 0x1116}, {u"ㄷㄱ", 0x1117},
    {u"ㄹㄴ", 0x1118}, {u"ㄹㄹ", 0x1119}, {u"ㄹㅎ", 0x111A}, {u"ㄹㅇ", 0x111B}, {u"ㅁㅂ", 0x111C}, {u"ㅁㅇ", u'ㅱ'},
    {u"ㅂㄱ", 0x111E}, {u"ㅂㄴ", 0x111F}, {u"ㅂㄷ", 0x1120}, {u"ㅂㅅ", 0x1121}, {u"ㅂㅈ", 0x1127}, {u"ㅂㅊ", 0x1128},
    {u"ㅂㅌ", 0x1129}, {u"ㅂㅍ", 0x112A}, {u"ㅂㅇ", u'ㅸ'}, {u"ㅃㅇ", u'ㅹ'},
    {u"ㅅㄱ", 0x112D}, {u"ㅅㄴ", 0x112E}, {u"ㅅㄷ", 0x112F}, {u"ㅅㄹ", 0x1130}, {u"ㅅㅁ", 0x1131}, {u"ㅅㅂ", 0x1132},
    {u"ㅅㅇ", 0x1135}, {u"ㅅㅈ", 0x1136}, {u"ㅅㅊ", 0x1137}, {u"ㅅㅋ", 0x1138}, {u"ㅅㅌ", 0x1139}, {u"ㅅㅍ", 0x113A},
    {u"ㅅㅎ", 0x113B}, {u"ㅇㄱ", 0x1141}, {u"ㅇㄷ", 0x1142}, {u"ㅇㅁ", 0x1143}, {u"ㅇㅂ", 0x1144}, {u"ㅇㅅ", 0x1145},
    {u"ㅇㅿ", 0x1146}, {u"ㅇㅇ", 0x1147}, {u"ㅇㅈ", 0x1148}, {u"ㅇㅊ", 0x1149}, {u"ㅇㅌ", 0x114A}, {u"ㅇㅍ", 0x114B},
    {u"ㅈㅇ", 0x114D}, {u"ㅊㅋ", 0x1152}, {u"ㅊㅎ", 0x1153}, {u"ㅍㅂ", 0x1156}, {u"ㅍㅇ", u'ㆄ'}, {u"ㅎㅎ", u'ㆅ'},
};
// Length of the cluster at the start of s (0 = none) and its initial.
size_t clusterAt(const std::vector<char16_t> &s, char16_t *initial) {
    if (!clustersOn()) return 0;
    for (const Cluster &c : CLUSTERS) {
        const size_t n = std::char_traits<char16_t>::length(c.seq);
        if (s.size() >= n && std::equal(c.seq, c.seq + n, s.begin())) { *initial = c.initial; return n; }
    }
    return 0;
}

bool validInitial(char16_t c) { return indexIn(CHO, 19, c) >= 0 || oldConsonant(c) || isConjoiningInitial(c); }
bool validFinal(char16_t c) {
    if (indexIn(JONG, 28, c) > 0) return true;
    const OldConsonant *o = oldConsonant(c);
    return o && o->final;
}

char16_t combineVowel(char16_t a, char16_t b) {
    static const char16_t t[][3] = {{u'ㅗ',u'ㅏ',u'ㅘ'},{u'ㅗ',u'ㅐ',u'ㅙ'},{u'ㅗ',u'ㅣ',u'ㅚ'},
        {u'ㅜ',u'ㅓ',u'ㅝ'},{u'ㅜ',u'ㅔ',u'ㅞ'},{u'ㅜ',u'ㅣ',u'ㅟ'},{u'ㅡ',u'ㅣ',u'ㅢ'},
        {u'ㆍ',u'ㅣ',u'ㆎ'},{u'ㆍ',u'ㆍ',char16_t(0x11A2)}};
    for (auto &r : t) if (r[0] == a && r[1] == b) return r[2];
    return 0;
}
char16_t combineFinal(char16_t a, char16_t b) {
    static const char16_t t[][3] = {{u'ㄱ',u'ㅅ',u'ㄳ'},{u'ㄴ',u'ㅈ',u'ㄵ'},{u'ㄴ',u'ㅎ',u'ㄶ'},
        {u'ㄹ',u'ㄱ',u'ㄺ'},{u'ㄹ',u'ㅁ',u'ㄻ'},{u'ㄹ',u'ㅂ',u'ㄼ'},{u'ㄹ',u'ㅅ',u'ㄽ'},
        {u'ㄹ',u'ㅌ',u'ㄾ'},{u'ㄹ',u'ㅍ',u'ㄿ'},{u'ㄹ',u'ㅎ',u'ㅀ'},{u'ㅂ',u'ㅅ',u'ㅄ'},
        {u'ㄹ',u'ㆆ',char16_t(0x11D9)},{u'ㄹ',u'ㅿ',char16_t(0x11D7)}};   // old: ㄹㆆ, ㄹㅿ
    for (auto &r : t) if (r[0] == a && r[1] == b) return r[2];
    return 0;
}

struct Parsed { bool ok = false; char16_t cho = 0, jung = 0, jong = 0; };

// Parse a sequence of typed jamo as one syllable block.
Parsed parse(const std::vector<char16_t> &s) {
    Parsed p;
    size_t i = 0, n = s.size();
    if (n == 0) return p;
    if (isConsonant(s[0])) {
        char16_t cl = 0;
        if (size_t k = clusterAt(s, &cl)) { p.cho = cl; i = k; }
        else if (!validInitial(s[0])) return p;
        else { p.cho = s[0]; i = 1; }
    }
    if (i < n && isVowel(s[i])) {
        p.jung = s[i++];
        if (i < n && isVowel(s[i])) {
            char16_t v = combineVowel(p.jung, s[i]);
            if (v) { p.jung = v; ++i; }
        }
    }
    if (!p.cho && !p.jung) return p;
    if (i < n) {
        if (!p.cho || !p.jung || !isConsonant(s[i]) || !validFinal(s[i])) return p;   // not ㄸ ㅃ ㅉ ㆅ ㅹ, initials
        p.jong = s[i++];
        if (i < n && isConsonant(s[i])) {
            char16_t f = combineFinal(p.jong, s[i]);
            if (f) { p.jong = f; ++i; }
        }
    }
    p.ok = (i == n);
    return p;
}

// Conjoining forms for an old syllable (0 = none).
char16_t initialOf(char16_t c) {
    if (int i = indexIn(CHO, 19, c); i >= 0) return char16_t(0x1100 + i);
    if (const OldConsonant *o = oldConsonant(c)) return o->initial;
    return isConjoiningInitial(c) ? c : 0;
}
char16_t vowelOf(char16_t c) {
    if (int i = indexIn(JUNG, 21, c); i >= 0) return char16_t(0x1161 + i);
    if (c == u'ㆍ') return 0x119E;
    if (c == u'ㆎ') return 0x11A1;
    return c >= 0x1160 && c <= 0x11A7 ? c : 0;
}
char16_t finalOf(char16_t c) {
    if (int i = indexIn(JONG, 28, c); i > 0) return char16_t(0x11A8 + i - 1);
    if (const OldConsonant *o = oldConsonant(c)) return o->final;
    return c >= 0x11A8 && c <= 0x11FF ? c : 0;
}

QString render(const Parsed &p) {
    if (!p.ok) return {};
    const bool modern = (!p.cho || indexIn(CHO, 19, p.cho) >= 0) && (!p.jung || indexIn(JUNG, 21, p.jung) >= 0)
                        && (!p.jong || indexIn(JONG, 28, p.jong) > 0);
    if (modern) {
        if (p.cho && p.jung) {
            int c = indexIn(CHO, 19, p.cho), v = indexIn(JUNG, 21, p.jung);
            int f = p.jong ? indexIn(JONG, 28, p.jong) : 0;
            return QString(QChar(char16_t(0xAC00 + (c * 21 + v) * 28 + f)));
        }
        return QString(QChar(p.cho ? p.cho : p.jung));
    }
    if (!p.cho || !p.jung) {                  // a lone old letter
        const char16_t c = p.cho ? p.cho : p.jung;
        return QString(QChar(c == 0x11A2 ? char16_t(0x11A2) : c));
    }
    QString out;
    out += QChar(initialOf(p.cho));
    out += QChar(vowelOf(p.jung));
    if (p.jong) out += QChar(finalOf(p.jong));
    return out;
}

// Input language for physical keyboards, shared with the on-screen keyboard and the indicator.
bool g_korean = false;              // the input language composes Hangul
bool composesHangul() { return rmpplang::inputMethod(rmpplang::currentInput()) == QLatin1String("compose:hangul"); }
void applyInput(const char *why);
void noteJamo(char16_t j);          // a jamo was typed (swipe.cpp part below)
bool oldLettersOn();                // the input language types old letters (old_letters=1)

// Input languages without letter case (Hangul composition, kana, pinyin, Hanja): no automatic Shift.
bool caselessInput() {
    const QString code = rmpplang::currentInput();
    const QString kind = rmpplang::convertKind(code);
    return rmpplang::inputMethod(code) == QLatin1String("compose:hangul") || kind == QLatin1String("kana")
        || kind == QLatin1String("pinyin") || kind == QLatin1String("hanja");
}

// Hardware keyboards: a tap of left Alt alone turns the jamo just typed into the next letter of its row (the same
// order as the on-screen swipes: left, right, up), and back to the plain letter.
const char16_t *altCycle(char16_t base) {
    static const char16_t *rows[] = {u"ㅈᅎᅐ", u"ㅊᅔᅕ", u"ㅅᄼᄾㅿ", u"ㄹㅿ",
                                     u"ㅇㆁㆆ", u"ㅎㆆㆅ", u"ㅂㅸ", u"ㅁㅱ", u"ㅍㆄ", u"ㅏㆍ"};
    for (const char16_t *r : rows) if (r[0] == base) return r;
    return nullptr;
}

// Old syllables are conjoining jamo (2-3 characters drawn as one). xochitl draws them right when they are inserted,
// but not when they replace text in place (parts stay blank until the line is laid out again, tested on 3.29):
// the composer then deletes the old syllable and inserts the new one as two edits.
bool hasConjoining(const QString &s) {
    for (QChar c : s) {
        const char16_t u = c.unicode();
        if ((u >= 0x1100 && u <= 0x11FF) || (u >= 0xA960 && u <= 0xA97F) || (u >= 0xD7B0 && u <= 0xD7FF)
            || u == 0x302E || u == 0x302F) return true;
    }
    return false;
}
class HangulFilter : public QObject {
public:
    using QObject::QObject;

    void sendOwn(QObject *obj, const QString &text, int replace) {
        QInputMethodEvent im;
        if (replace > 0) im.setCommitString(text, -replace, replace);
        else im.setCommitString(text);
        ownSend = true;
        QCoreApplication::sendEvent(obj, &im);
        ownSend = false;
    }
    // Replace the prevLen characters before the cursor with out, in an event we write ourselves.
    void replaceBefore(QObject *obj, const QString &before, const QString &out, int prevLen) {
        if (prevLen > 0 && (hasConjoining(before) || hasConjoining(out))) {
            sendOwn(obj, QString(), prevLen);
            sendOwn(obj, out, 0);
        } else {
            sendOwn(obj, out, prevLen);
        }
    }
    // The same, rewriting an incoming event; returns how far the cursor moves from where it is now.
    int rewrite(QObject *obj, QInputMethodEvent *e, const QString &before, const QString &out, int prevLen) {
        if (prevLen > 0 && (hasConjoining(before) || hasConjoining(out))) {
            sendOwn(obj, QString(), prevLen);
            e->setCommitString(out);
            return int(out.size());
        }
        e->setCommitString(out, -prevLen, prevLen);
        return int(out.size()) - prevLen;
    }

    // A swipe on a key: the jamo it just typed becomes an old letter (ㅈ -> ᅎ). Called after the commit was applied.
    void replaceLast(char16_t from, char16_t to) {
        QObject *obj = QGuiApplication::focusObject();
        if (!obj || block.empty() || block.back() != from || !stillComposing(obj)) return;
        const int prevLen = int(lastOut.size());
        const QString before = lastOut;
        std::vector<char16_t> grown = block;
        grown.back() = to;
        const Parsed p = parse(grown);
        QString out;
        if (p.ok) {
            block = grown;
            lastOut = render(p);
            out = lastOut;
        } else {                       // e.g. 맛 + swipe on ㅅ -> 마 + ᄼ (an old initial cannot be a final)
            std::vector<char16_t> prev(block.begin(), block.end() - 1);
            const Parsed pp = parse(prev);
            if (prev.empty() || !pp.ok) return;
            block.assign(1, to);
            lastOut = render(parse(block));
            out = render(pp) + lastOut;
        }
        replaceBefore(obj, before, out, prevLen);
        owner = obj;
        lastCursor = cursorOf(obj);
    }

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override {
        switch (ev->type()) {
        case QEvent::InputMethod:
            return onInputMethod(obj, static_cast<QInputMethodEvent *>(ev));
        case QEvent::KeyPress:
            return onKeyPress(obj, static_cast<QKeyEvent *>(ev));
        case QEvent::KeyRelease:
            onKeyRelease(obj, static_cast<QKeyEvent *>(ev));
            break;
        case QEvent::InputMethodQuery:
            return onQuery(obj, static_cast<QInputMethodQueryEvent *>(ev));
        case QEvent::ShortcutOverride:
            if (dbg()) qWarning("[hangul] shortcutOverride key=0x%x obj=%s", static_cast<QKeyEvent *>(ev)->key(), obj->metaObject()->className());
            break;
        case QEvent::FocusIn:
        case QEvent::FocusOut:
            reset();
            break;
        default:
            break;
        }
        return false;
    }

private:
    std::vector<char16_t> block;   // jamo typed into the current syllable
    QString lastOut;               // the character we last left before the cursor
    QObject *owner = nullptr;      // the text field we composed in
    int lastCursor = -1;
    QEvent *lastEvent = nullptr;   // event we already rewrote
    QString lastSet;               // commit string we wrote into it
    bool ownSend = false;

    void reset() { block.clear(); lastOut.clear(); owner = nullptr; lastCursor = -1; }

    // Is the character before the cursor still the one we produced?
    bool stillComposing(QObject *obj) {
        if (block.empty() || obj != owner) return false;
        QInputMethodQueryEvent q(Qt::ImSurroundingText | Qt::ImCursorPosition);
        QCoreApplication::sendEvent(obj, &q);
        QString text = q.value(Qt::ImSurroundingText).toString();
        QVariant cv = q.value(Qt::ImCursorPosition);
        if (text.isEmpty() || !cv.isValid()) return true;  // field gives no info: trust our state
        int cur = cv.toInt();
        if (cur <= 0 || cur > text.size()) return false;
        if (lastCursor >= 0 && cur != lastCursor) return false;
        return cur >= lastOut.size() && text.mid(cur - lastOut.size(), lastOut.size()) == lastOut;
    }

    int cursorOf(QObject *obj) {
        QInputMethodQueryEvent q(Qt::ImCursorPosition);
        QCoreApplication::sendEvent(obj, &q);
        QVariant v = q.value(Qt::ImCursorPosition);
        return v.isValid() ? v.toInt() : -1;
    }

    bool onInputMethod(QObject *obj, QInputMethodEvent *e) {
        if (ownSend) return false;
        if (e == lastEvent && e->commitString() == lastSet) return false;  // re-delivered
        if (obj != QGuiApplication::focusObject()) return false;
        QString commit = e->commitString();
        const bool plain = e->preeditString().isEmpty() && e->replacementLength() == 0;

        // Type Folio keys can reach the text field as input-method commits (xochitl's own input context)
        // rather than key events. In Korean mode, map a single Latin letter to its 2-beolsik jamo here too.
        if (g_korean && plain && commit.size() == 1) {
            const char16_t c = commit.at(0).unicode();
            char16_t j = 0;
            if (c >= u'a' && c <= u'z') j = jamoForKey(Qt::Key_A + (c - u'a'), false);
            else if (c >= u'A' && c <= u'Z') j = jamoForKey(Qt::Key_A + (c - u'A'), true);
            if (j) {
                commit = QString(QChar(j));
                e->setCommitString(commit);
            }
        }

        if (!(plain && commit.size() == 1 && isJamo(commit.at(0).unicode()))) {
            // Empty commit replacing the previous char acts as a backspace.
            if (commit.isEmpty() && e->replacementStart() == -1 && e->replacementLength() == 1
                && stillComposing(obj) && block.size() > 1) {
                const int prev = int(lastOut.size());
                const QString before = lastOut;
                block.pop_back();
                lastOut = render(parse(block));
                rewrite(obj, e, before, lastOut, prev);
                lastEvent = e; lastSet = lastOut;
                return false;
            }
            if (!commit.isEmpty() || e->replacementLength() != 0) reset();
            return false;
        }

        const char16_t j = commit.at(0).unicode();
        noteJamo(j);
        if (!stillComposing(obj)) block.clear();

        if (!block.empty()) {
            std::vector<char16_t> grown = block;
            grown.push_back(j);
            Parsed p = parse(grown);
            const int prevLen = int(lastOut.size());
            if (p.ok) {
                block = grown;
                const QString before = lastOut;
                lastOut = render(p);
                finish(obj, rewrite(obj, e, before, lastOut, prevLen));
                lastEvent = e; lastSet = lastOut;
                return false;
            }
            // A vowel after a final consonant: the consonant moves to a new syllable.
            Parsed cur = parse(block);
            if (isVowel(j) && cur.ok && cur.jong) {
                std::vector<char16_t> prev(block.begin(), block.end() - 1);
                std::vector<char16_t> next{block.back(), j};
                Parsed pp = parse(prev), pn = parse(next);
                if (pp.ok && pn.ok) {
                    QString out = render(pp) + render(pn);
                    const QString before = lastOut;
                    block = next;
                    lastOut = render(pn);
                    finish(obj, rewrite(obj, e, before, out, prevLen));
                    lastEvent = e; lastSet = out;
                    return false;
                }
            }
        }
        block.assign(1, j);
        lastOut = QString(QChar(j));
        finish(obj, 1);
        return false;
    }

    // Remember where the cursor will be after the event is applied.
    void finish(QObject *obj, int delta) {
        owner = obj;
        lastEvent = nullptr; lastSet.clear();
        int c = cursorOf(obj);
        lastCursor = (c >= 0) ? c + delta : -1;
    }

    // ---- physical keyboard (Type Folio / Bluetooth) ----
    ulong lastToggleTs = ~0UL;
    bool debug = qEnvironmentVariableIntValue("HANGUL_DEBUG") != 0;
    bool dbg() const { return debug || rmpplang::tracing(); }   // or `rmpp-lang probe trace on`

    static bool isToggleKey(const QKeyEvent *k) {
        const quint32 sc = k->nativeScanCode();
        return k->key() == Qt::Key_Hangul || k->key() == Qt::Key_AltGr
            || sc == 100 || sc == 108      // KEY_RIGHTALT (evdev / +8)
            || sc == 126 || sc == 134;     // KEY_RIGHTMETA (evdev / +8)
    }

    static char16_t jamoForKey(int key, bool shift) {
        static const char16_t base[26] = {   // a..z on 2-beolsik
            u'ㅁ',u'ㅠ',u'ㅊ',u'ㅇ',u'ㄷ',u'ㄹ',u'ㅎ',u'ㅗ',u'ㅑ',u'ㅓ',u'ㅏ',u'ㅣ',u'ㅡ',
            u'ㅜ',u'ㅐ',u'ㅔ',u'ㅂ',u'ㄱ',u'ㄴ',u'ㅅ',u'ㅕ',u'ㅍ',u'ㅈ',u'ㅌ',u'ㅛ',u'ㅋ'};
        if (key < Qt::Key_A || key > Qt::Key_Z) return 0;
        char16_t j = base[key - Qt::Key_A];
        if (shift) {
            switch (j) {
            case u'ㅂ': return u'ㅃ'; case u'ㅈ': return u'ㅉ'; case u'ㄷ': return u'ㄸ';
            case u'ㄱ': return u'ㄲ'; case u'ㅅ': return u'ㅆ'; case u'ㅐ': return u'ㅒ';
            case u'ㅔ': return u'ㅖ'; default: break;
            }
        }
        return j;
    }

    // ---- no automatic Shift at the start of a sentence for Korean, Japanese, Chinese (developer's request) ----
    // The on-screen keyboard turns Shift on at the start of text (ㄱ -> ㄲ in Hangul). The field answers the
    // keyboard's hints query; add Qt::ImhNoAutoUppercase while the input language has no letter case.
    bool inQuery = false;
    bool onQuery(QObject *obj, QInputMethodQueryEvent *q) {
        if (inQuery || !(q->queries() & Qt::ImHints) || !caselessInput()) return false;
        inQuery = true;
        obj->event(q);                          // let the field answer first
        inQuery = false;
        const int hints = q->value(Qt::ImHints).toInt();
        q->setValue(Qt::ImHints, hints | Qt::ImhNoAutoUppercase);
        return true;
    }

    // ---- left Alt: cycle the jamo just typed through its old letters ----
    bool altAlone = false;          // left Alt is down and no other key came since
    char16_t cycleBase = 0;         // plain letter of the row being cycled

    static bool isLeftAlt(const QKeyEvent *k) { return k->key() == Qt::Key_Alt && !isToggleKey(k); }

    void onKeyRelease(QObject *obj, QKeyEvent *k) {
        // One key event reaches this filter once per object on its way (the window first, then the focused item,
        // then its parents): only the focused item's copy counts, or the window's copy clears altAlone first.
        if (!isLeftAlt(k) || k->isAutoRepeat() || obj != QGuiApplication::focusObject()) return;
        const bool alone = altAlone;
        altAlone = false;
        if (dbg())
            qWarning("[hangul] alt release alone=%d focus=%d old=%d block=%d composing=%d obj=%s", int(alone),
                     int(obj == QGuiApplication::focusObject()), int(oldLettersOn()), int(block.size()),
                     int(!block.empty() && stillComposing(obj)), obj->metaObject()->className());
        if (!alone || !oldLettersOn() || block.empty()
            || !stillComposing(obj)) return;
        const char16_t cur = block.back();
        const char16_t *row = cycleBase ? altCycle(cycleBase) : nullptr;
        if (!row || !std::char_traits<char16_t>::find(row, std::char_traits<char16_t>::length(row), cur)) {
            row = altCycle(cur);
            if (!row) return;
            cycleBase = cur;
        }
        const size_t n = std::char_traits<char16_t>::length(row);
        const size_t i = std::char_traits<char16_t>::find(row, n, cur) - row;
        replaceLast(cur, row[(i + 1) % n]);
    }

    bool onKeyPress(QObject *obj, QKeyEvent *k) {
        const bool atFocus = (obj == QGuiApplication::focusObject());
        if (dbg())
            qWarning("[hangul] key=0x%x sc=%u mods=0x%x text=%s obj=%s focus=%d", k->key(), k->nativeScanCode(),
                     uint(k->modifiers()), qPrintable(k->text()), obj->metaObject()->className(), int(atFocus));
        if (isLeftAlt(k)) {
            if (atFocus && !k->isAutoRepeat()) altAlone = true;
            return false;
        }
        if (atFocus) {
            altAlone = false;
            if (k->key() != Qt::Key_Shift) cycleBase = 0;
        }

        // Ctrl+Space: toggle, and swallow it so no space is typed.
        if (k->key() == Qt::Key_Space && (k->modifiers() & ~Qt::KeypadModifier) == Qt::ControlModifier) {
            if (rmpplang::inputCycle().size() < 2) return false;
            if (!k->isAutoRepeat() && k->timestamp() != lastToggleTs) {
                lastToggleTs = k->timestamp();
                rmpplang::cycleInput();
                applyInput("key");
                reset();
            }
            return true;
        }
        if (isToggleKey(k)) {
            if (rmpplang::inputCycle().size() < 2) return false;
            if (atFocus && !k->isAutoRepeat()) {
                rmpplang::cycleInput();
                applyInput("key");
                reset();
            }
            return false;
        }
        if (!atFocus) return false;

        if (k->key() == Qt::Key_Backspace && k->modifiers() == Qt::NoModifier)
            return onBackspace(obj);

        const auto mods = k->modifiers() & ~(Qt::ShiftModifier | Qt::KeypadModifier);
        if (g_korean && mods == Qt::NoModifier) {
            if (char16_t j = jamoForKey(k->key(), k->modifiers() & Qt::ShiftModifier)) {
                QInputMethodEvent im;
                im.setCommitString(QString(QChar(j)));
                QCoreApplication::sendEvent(obj, &im);   // composed by onInputMethod
                return true;                             // swallow the Latin key
            }
        }
        if (k->key() != Qt::Key_Shift) reset();
        return false;
    }

    bool onBackspace(QObject *obj) {
        if (block.size() <= 1 || !stillComposing(obj)) {
            reset();
            return false;
        }
        const int prev = int(lastOut.size());
        const QString before = lastOut;
        block.pop_back();
        lastOut = render(parse(block));
        replaceBefore(obj, before, lastOut, prev);
        owner = obj;
        lastCursor = cursorOf(obj);
        return true;   // swallow the real backspace
    }
};

// External (Bluetooth bus 0005 / USB bus 0003) keyboards now attached, by their MAC/serial ("U: Uniq=").
QStringList externalKeyboards() {
    QFile f(QStringLiteral("/proc/bus/input/devices"));
    if (!f.open(QIODevice::ReadOnly)) return {};
    QStringList out;
    bool ext = false;
    QString uniq;
    const QList<QByteArray> lines = f.readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (line.startsWith("I:")) { ext = line.contains("Bus=0005") || line.contains("Bus=0003"); uniq.clear(); }
        else if (line.startsWith("U: Uniq=")) uniq = QString::fromLatin1(line.mid(8)).trimmed().toUpper();
        else if (line.startsWith("H:") && ext && line.contains("kbd")) out << (uniq.isEmpty() ? QStringLiteral("?") : uniq);
    }
    return out;
}

bool externalKeyboardPresent() { return !externalKeyboards().isEmpty(); }

// Keyboards set to "Type Folio mode" in the Bluetooth page (rmpp-bt writes this file: one "ADDRESS=folio" per line).
bool anyFolioKeyboard(const QStringList &present) {
    QFile f(QStringLiteral("/home/root/.config/rmpp-bt/keyboards.conf"));
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QList<QByteArray> lines = f.readAll().split('\n');
    for (const QByteArray &line : lines) {
        const QList<QByteArray> kv = line.trimmed().split('=');
        if (kv.size() == 2 && kv[1] == "folio" && present.contains(QString::fromLatin1(kv[0]).toUpper())) return true;
    }
    return false;
}

// Visual-tree search for an item that carries a "keyboardInfo" property (VirtualKeyboardWindow.qml).
QObject *keyboardInfoInTree(QQuickItem *it, int depth = 0) {
    if (!it || depth > 200) return nullptr;
    QVariant v = it->property("keyboardInfo");
    if (QObject *o = v.value<QObject *>()) return o;
    const auto kids = it->childItems();
    for (QQuickItem *k : kids)
        if (QObject *o = keyboardInfoInTree(k, depth + 1)) return o;
    return nullptr;
}

QObject *findKeyboardInfo() {
    const auto windows = QGuiApplication::allWindows();
    for (QWindow *w : windows) {
        auto *qw = qobject_cast<QQuickWindow *>(w);
        if (!qw) continue;
        // "Use global KeyboardInfo": a context property on the engine's root context.
        const auto kids = qw->contentItem()->childItems();
        for (QQuickItem *k : kids) {
            if (QQmlEngine *eng = qmlEngine(k)) {
                QVariant v = eng->rootContext()->contextProperty(QStringLiteral("KeyboardInfo"));
                if (QObject *o = v.value<QObject *>()) return o;
            }
        }
        if (QObject *o = keyboardInfoInTree(qw->contentItem())) return o;
    }
    return nullptr;
}

QQuickItem *findByClassPrefix(QQuickItem *root, const char *prefix, int depth = 0) {
    if (!root || depth > 200) return nullptr;
    if (qstrncmp(root->metaObject()->className(), prefix, qstrlen(prefix)) == 0) return root;
    const auto kids = root->childItems();
    for (QQuickItem *k : kids)
        if (QQuickItem *f = findByClassPrefix(k, prefix, depth + 1)) return f;
    return nullptr;
}

QQuickItem *findKeyboardPanel() {
    for (QWindow *w : QGuiApplication::allWindows())
        if (auto *qw = qobject_cast<QQuickWindow *>(w))
            if (QQuickItem *p = findByClassPrefix(qw->contentItem(), "KeyboardPanel")) return p;
    return nullptr;
}

bool setFakeConnected(QObject *info, bool on) {
    const QMetaObject *mo = info->metaObject();
    for (int i = 0; i < mo->methodCount(); ++i) {
        QMetaMethod m = mo->method(i);
        if (m.name() != "setFakeKeyboardConnected") continue;
        return m.parameterCount() == 1 ? m.invoke(info, Qt::DirectConnection, Q_ARG(bool, on))
                                       : (on && m.invoke(info, Qt::DirectConnection));
    }
    return false;
}

// Modes while an external keyboard is attached:
//  keys  (default): fold only the on-screen keys (KeyboardPanel.keyboardConnected); the bottom format bar stays.
//  folio (per keyboard, set in the Bluetooth page): xochitl treats it as a Type Folio (setFakeKeyboardConnected).
void syncExternalKeyboard() {
    enum Mode { None, Keys, Folio };
    static Mode current = None;
    static bool fakeOn = false;
    const QStringList present = externalKeyboards();
    const Mode want = present.isEmpty() ? None : (anyFolioKeyboard(present) ? Folio : Keys);

    QObject *info = findKeyboardInfo();
    if (info) {
        const bool needFake = (want == Folio);
        if (needFake != fakeOn && setFakeConnected(info, needFake)) fakeOn = needFake;
    }
    if (QQuickItem *panel = findKeyboardPanel()) {
        const bool realFolio = info && !fakeOn && info->property("keyboardConnected").toBool();
        const bool fold = (want != None) || realFolio || fakeOn;
        if (panel->property("keyboardConnected").toBool() != fold) panel->setProperty("keyboardConnected", fold);
    }
    if (want != current) {
        qWarning("[hangul] external keyboard: %s", want == None ? "none" : want == Keys ? "keys folded" : "Type Folio mode");
        current = want;
    }
}

// ---- input language: shared by physical keyboards, the on-screen keyboard and the indicator ----

QQmlPropertyMap *g_state = nullptr;      // "korean" (bool) for QML, "command" written by QML
QString g_lastVkLanguage;                // on-screen keyboard language seen last
QString g_latinLanguage = QStringLiteral("en_US");

QObject *findVirtualKeyboard() {
    QQuickItem *panel = findKeyboardPanel();
    return panel ? panel->property("virtualKeyboard").value<QObject *>() : nullptr;
}

// The input language changed (key, indicator, globe key, settings): Korean composition, indicator, on-screen keyboard.
void applyInput(const char *why) {
    const QString cur = rmpplang::currentInput();
    const bool on = composesHangul();
    if (g_korean != on) qWarning("[hangul] Korean input: %s (%s)", on ? "on" : "off", why);
    g_korean = on;
    if (g_state) {
        g_state->insert(QStringLiteral("korean"), on);
        g_state->insert(QStringLiteral("label"), rmpplang::inputLabel());
        g_state->insert(QStringLiteral("enabled"), rmpplang::inputCycle().size() > 1);
        g_state->insert(QStringLiteral("old"), on && rmpplang::oldLetters(cur));
        g_state->insert(QStringLiteral("caseless"), caselessInput());
    }
    // Keep the on-screen keyboard on the same language (only if that layout is one of its enabled languages).
    if (qstrcmp(why, "screen") == 0) return;
    if (QObject *vk = findVirtualKeyboard()) {
        const QString vkCur = vk->property("language").toString();
        QString want = rmpplang::screenLayoutFor(cur);
        if (want.isEmpty()) want = g_latinLanguage;
        const QStringList langs = vk->property("languages").toStringList();
        // A layout that is not turned on in Language & keyboard cannot be shown: stay on the Latin layout then
        // (setting it anyway left the on-screen keyboard without keys).
        if (!langs.contains(want)) want = g_latinLanguage;
        if (vkCur != want && langs.contains(want) && vk->setProperty("language", want))
            g_lastVkLanguage = want;
    }
}

} // namespace
// xochitl parses a layout when the keyboard's language is set; selecting it again in Language & keyboard reloads
// it. Do the same: another language, then this one again (in one event, before anything is painted).
void rmpplang::reloadScreenLayout(const QStringList &layouts) {
    if (g_state) {   // another input method's layout under the same id: measure its rows again
        QVariantMap m = g_state->value(QStringLiteral("layoutUnits")).toMap();
        for (const QString &l : layouts) m.remove(l);
        g_state->insert(QStringLiteral("layoutUnits"), m);
    }
    QObject *vk = findVirtualKeyboard();
    if (!vk) return;
    const QString cur = vk->property("language").toString();
    if (!layouts.contains(cur)) return;
    const QString other = cur == g_latinLanguage ? QStringLiteral("en_US") : g_latinLanguage;
    const bool ok = vk->setProperty("language", other) && vk->setProperty("language", cur);
    qWarning("[rmpp-lang] on-screen keyboard %s reloaded: %s", qPrintable(cur), ok ? "ok" : "FAILED");
}
namespace {

// Follow the globe key: when the on-screen language changes, the physical keyboard follows.
void followScreenLanguage() {
    QObject *vk = findVirtualKeyboard();
    if (!vk) return;
    const QString lang = vk->property("language").toString();
    if (lang.isEmpty() || lang == g_lastVkLanguage) return;
    g_lastVkLanguage = lang;
    const QString code = rmpplang::inputForScreenLayout(lang);
    if (code == QLatin1String("en")) g_latinLanguage = lang;
    rmpplang::setInput(code);
    applyInput("screen");
}

// Old Hangul palette: a "옛" button left of the conversion button (same place on both bars); it opens rows of old letters above the bar.
// A tap sends the letter to the text field like a key, so the Hangul engine composes it (initials, vowels, finals);
// 방점 (U+302E one dot, U+302F two dots) go in as they are, after the syllable.
const char *kOldQml = R"QML(
import QtQuick
Item {
    id: root
    anchors.fill: parent
    z: 7
    visible: !!hangul.old
    property bool open: false
    onVisibleChanged: open = false
    readonly property var rows: [
        ["ㆍ", "ㅿ", "ㆆ", "ㆁ", "ㅸ", "ㅱ", "ㆄ", "ㆅ", "ㅹ"],
        ["\u1122", "\u1123", "\u1127", "\u1129", "\u1120", "\u1121", "\u112D", "\u112F", "\u1132", "\u1136"],
        ["\u113C", "\u113E", "\u114E", "\u1150", "\u1154", "\u1155", "\u302E", "\u302F"]
    ]
    Rectangle {
        width: 76; height: 56; radius: 10
        anchors.right: parent.right; anchors.rightMargin: 240
        anchors.verticalCenter: parent.verticalCenter
        color: root.open ? "white" : "black"
        border.color: "white"; border.width: 2
        Text {
            anchors.centerIn: parent
            text: "옛"
            color: root.open ? "black" : "white"
            font.family: "Noto Sans KR"; font.weight: Font.Normal; font.pixelSize: 34
        }
        MouseArea { anchors.fill: parent; anchors.margins: -8; onClicked: root.open = !root.open }
    }
    Rectangle {
        visible: root.open
        anchors.right: parent.right; anchors.rightMargin: 16
        anchors.bottom: parent.top; anchors.bottomMargin: 8
        width: col.width + 24; height: col.height + 24; radius: 12
        color: "black"; border.color: "white"; border.width: 2
        Column {
            id: col
            anchors.centerIn: parent
            spacing: 8
            Repeater {
                model: root.rows
                Row {
                    spacing: 8
                    Repeater {
                        model: modelData
                        Rectangle {
                            width: 84; height: 76; radius: 8; color: "white"
                            Text {
                                anchors.centerIn: parent
                                // the font draws a lone 방점 on its own dotted circle
                                text: modelData
                                color: "black"
                                font.family: "Noto Sans KR"; font.pixelSize: 40
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: hangul.command = "insert:" + modelData + "#" + Date.now()
                            }
                        }
                    }
                }
            }
        }
    }
}
)QML";

void attachOldPalette(QQuickItem *bar, const char *where) {
    if (!bar || bar->property("_hangulOld").toBool()) return;
    QQmlEngine *eng = qmlEngine(bar);
    if (!eng) return;
    bar->setProperty("_hangulOld", true);
    auto *ctx = new QQmlContext(eng->rootContext(), bar);
    ctx->setContextProperty(QStringLiteral("hangul"), g_state);
    QQmlComponent comp(eng);
    comp.setData(QByteArray(kOldQml), QUrl(QStringLiteral("qrc:/hangul/OldPalette.qml")));
    QObject *o = comp.beginCreate(ctx);
    auto *item = qobject_cast<QQuickItem *>(o);
    if (!item) {
        for (const auto &e : comp.errors()) qWarning("[hangul] %s", qPrintable(e.toString()));
        delete o;
        return;
    }
    item->setParentItem(bar);
    item->setParent(bar);
    comp.completeCreate();
    qWarning("[hangul] old Hangul palette added to the %s", where);
}

void syncOldPalette() {
    for (QWindow *w : QGuiApplication::allWindows())
        if (auto *qw = qobject_cast<QQuickWindow *>(w))
            attachOldPalette(findByClassPrefix(qw->contentItem(), "FormatMenuVirtualKeyboard"), "format bar");
    attachOldPalette(rmpplang::keyboardBar(), "keyboard bar");
}

// A letter from the palette, typed into the focused field as if from the keyboard.
void insertOld(const QString &s) {
    QObject *obj = QGuiApplication::focusObject();
    if (!obj || s.isEmpty()) return;
    QInputMethodEvent im;
    im.setCommitString(s);
    QCoreApplication::sendEvent(obj, &im);
}

// ---- old letters by swiping a key (with old_letters on) ----
// On-screen keys type on press; a swipe that ends more than kSwipe px left / right / up replaces the jamo the key
// just typed: ㅈ ㅊ ㅅ left = 치두음 ᅎ ᅔ ᄼ (z c s), right = 정치음 ᅐ ᅕ ᄾ (zh ch sh) -- the long stroke of the
// letter points that way --, up = the other old letter of the key. Small marks on those keys show the targets.
constexpr qreal kSwipe = 40;
struct SwipeTarget { char16_t key, left, right, up; };
const SwipeTarget SWIPES[] = {
    {u'ㅈ', 0x114E, 0x1150, 0}, {u'ㅊ', 0x1154, 0x1155, 0}, {u'ㅅ', 0x113C, 0x113E, u'ㅿ'},
    // xochitl types a key's Shift letter when the key is swiped (seen on 3.29: ㅅ swiped -> ㅆ)
    {u'ㅉ', 0x114E, 0x1150, 0}, {u'ㅆ', 0x113C, 0x113E, u'ㅿ'}, {u'ㅃ', 0, 0, u'ㅸ'},
    {u'ㄹ', 0, 0, u'ㅿ'}, {u'ㅇ', 0, 0, u'ㆁ'}, {u'ㅎ', 0, 0, u'ㆆ'}, {u'ㅂ', 0, 0, u'ㅸ'},
    {u'ㅁ', 0, 0, u'ㅱ'}, {u'ㅍ', 0, 0, u'ㆄ'}, {u'ㅏ', 0, 0, u'ㆍ'},
};
char16_t swipeTarget(char16_t key, char dir) {
    for (const auto &s : SWIPES)
        if (s.key == key) return dir == 'L' ? s.left : dir == 'R' ? s.right : dir == 'U' ? s.up : 0;
    return 0;
}

HangulFilter *g_hangul = nullptr;
char16_t g_lastJamo = 0;
qint64 g_lastJamoMs = 0, g_touchBeginMs = -1, g_pendingUntil = 0;
char g_pendingDir = 0;

bool oldLettersOn() { return composesHangul() && rmpplang::oldLetters(rmpplang::currentInput()); }
bool clustersOn() { return oldLettersOn() && rmpplang::currentInput() == QLatin1String("ko"); }

void applySwipe(char16_t jamo, char dir) {
    const char16_t to = swipeTarget(jamo, dir);
    if (!to || !g_hangul) return;
    QTimer::singleShot(0, g_hangul, [jamo, to] { g_hangul->replaceLast(jamo, to); });
}

void noteJamo(char16_t j) {
    g_lastJamo = j;
    g_lastJamoMs = QDateTime::currentMSecsSinceEpoch();
    if (g_pendingDir && g_lastJamoMs <= g_pendingUntil) applySwipe(j, g_pendingDir);   // key typed on release
    g_pendingDir = 0;
}

// A key press repaints the keyboard over the marks layer (the marks vanished after typing, seen on 3.29): redraw the
// marks once the key's highlight is gone, by changing their color by one step.
void nudgeMarks() {
    static int tick = 0;
    for (int ms : {350, 1000})
        QTimer::singleShot(ms, [] { if (g_state) g_state->insert(QStringLiteral("tick"), ++tick); });
}

class SwipeFilter : public QObject {
public:
    using QObject::QObject;
protected:
    QPointF start;
    bool eventFilter(QObject *obj, QEvent *ev) override {
        const auto t = ev->type();
        if (t != QEvent::TouchBegin && t != QEvent::TouchEnd) return false;
        auto *w = qobject_cast<QQuickWindow *>(obj);
        if (!w) return false;
        auto *pe = static_cast<QPointerEvent *>(ev);
        if (pe->points().isEmpty()) return false;
        const QPointF p = pe->points().first().scenePosition();
        if (t == QEvent::TouchBegin) {
            QQuickItem *panel = findKeyboardPanel();
            const bool onKeys = panel && panel->isVisible()
                && panel->mapRectToScene(QRectF(0, 0, panel->width(), panel->height())).contains(p);
            g_touchBeginMs = onKeys ? QDateTime::currentMSecsSinceEpoch() : -1;
            start = p;
            if (onKeys) {   // the Shift key (left end of the third row) touched: Shift is the user's own
                // Rows from the keyboard's bottom edge: bottom row centre 78 px up, Shift row centre ~213 px up.
                // The band stops above the bottom row, so a tap on the language key's top edge is no Shift touch.
                const QPointF k = panel->mapFromScene(p);
                const qreal sc = panel->width() / 1620.0;
                if (k.x() < 215 * sc && k.y() > panel->height() - 275 * sc && k.y() < panel->height() - 150 * sc)
                    g_state->insert(QStringLiteral("userShift"), double(QDateTime::currentMSecsSinceEpoch()));
            }
            return false;
        }
        if (g_touchBeginMs >= 0 && g_state->value(QStringLiteral("old")).toBool()) nudgeMarks();
        if (g_touchBeginMs < 0 || !oldLettersOn()) return false;
        const qreal dx = p.x() - start.x(), dy = p.y() - start.y();
        char dir = 0;
        if (qAbs(dx) >= kSwipe && qAbs(dx) > qAbs(dy)) dir = dx < 0 ? 'L' : 'R';
        else if (-dy >= kSwipe && qAbs(dy) > qAbs(dx)) dir = 'U';
        const qint64 begin = g_touchBeginMs;
        g_touchBeginMs = -1;
        if (!dir) return false;
        if (g_lastJamoMs >= begin) applySwipe(g_lastJamo, dir);      // typed on press (as seen on 3.29)
        else { g_pendingDir = dir; g_pendingUntil = QDateTime::currentMSecsSinceEpoch() + 400; }
        return false;
    }
};

// Small gray dots next to the letters of the keys that can be swiped, on each side that works, while old letters are
// on. xochitl's VirtualKeyboard paints its keys itself (one QQuickPaintedItem, no item per key), so the arrows sit
// in a layer over it at the key positions of the ko_KR layout, measured on the tablet (1620 px wide keyboard:
// row 1 starts at x 156, rows 2 and 3 at 231 / 372, one key every ~144.5 px; rows at y 85, 205, 331).
const char *kMarkQml = R"QML(
import QtQuick
Item {
    id: m
    property Item vk
    x: vk ? vk.x : 0; y: vk ? vk.y : 0
    width: vk ? vk.width : 0; height: vk ? vk.height : 0
    z: 50
    visible: !!hangul.old && !!vk && vk.visible && vk.language === "ko_KR" && !vk.symbolsSelected && !vk.shiftSelected
    readonly property real s: width / 1620
    // No automatic Shift for Korean, Japanese, Chinese (developer's request; the keyboard ignores
    // Qt::ImhNoAutoUppercase): Shift turned on without a touch on the Shift key goes off again. A switch to such a
    // language always clears Shift, also the user's own from the language before (Shift in Hangul is ㅃ ㅉ ㄸ ㄲ ㅆ).
    // Checked again shortly after, for a Shift the keyboard sets after its change signal.
    function noAutoShift(force) {
        if (vk && vk.shiftSelected && hangul.caseless && (force || Date.now() - (hangul.userShift || 0) > 1500))
            vk.shiftSelected = false;
    }
    function check(force) {
        noAutoShift(force);
        if (force) recheck.force = true;
        recheck.restart();
    }
    Timer {
        id: recheck
        property bool force: false
        interval: 250
        onTriggered: { m.noAutoShift(force); force = false; }
    }
    Component.onCompleted: check(false)
    onVkChanged: check(false)
    Connections {
        target: m.vk
        function onShiftSelectedChanged() { m.check(false); }
        function onVisibleChanged() { m.check(false); }
        function onLanguageChanged() { m.check(true); }
    }
    Connections {
        target: hangul
        function onValueChanged(key, value) { if (key === "caseless") m.check(true); }
    }
    // [row, index in row, left, right, up]
    readonly property var keys: [
        [0, 1, 1, 1, 0], [0, 4, 1, 1, 1], [1, 2, 0, 0, 1], [1, 3, 0, 0, 1], [1, 4, 0, 0, 1],
        [0, 0, 0, 0, 1], [1, 0, 0, 0, 1], [2, 2, 1, 1, 0], [2, 3, 0, 0, 1], [1, 7, 0, 0, 1] ]
    readonly property var x0: [156, 231, 372]
    readonly property var ys: [85, 205, 331]
    // Gray dots next to the letter on each side that can be swiped (developer: dots close to the letter, gray).
    readonly property real d: Math.max(6, 8 * s)
    readonly property real gap: 30 * s
    readonly property color dot: (hangul.tick || 0) % 2 ? "#8c8c8c" : "#909090"
    Repeater {
        model: m.keys
        Item {
            readonly property real cx: (m.x0[modelData[0]] + 144.5 * modelData[1]) * m.s
            readonly property real cy: m.ys[modelData[0]] * m.s
            Rectangle { visible: modelData[2] === 1; color: m.dot; radius: width / 2
                        width: m.d; height: m.d; x: parent.cx - m.gap - width / 2; y: parent.cy - height / 2 }
            Rectangle { visible: modelData[3] === 1; color: m.dot; radius: width / 2
                        width: m.d; height: m.d; x: parent.cx + m.gap - width / 2; y: parent.cy - height / 2 }
            Rectangle { visible: modelData[4] === 1; color: m.dot; radius: width / 2
                        width: m.d; height: m.d; x: parent.cx - width / 2; y: parent.cy - m.gap - height / 2 }
        }
    }
}
)QML";

QQuickItem *findItemOfClass(QQuickItem *root, const char *cls, int depth = 0) {
    if (!root || depth > 30) return nullptr;
    if (qstrcmp(root->metaObject()->className(), cls) == 0) return root;
    for (QQuickItem *c : root->childItems())
        if (QQuickItem *f = findItemOfClass(c, cls, depth + 1)) return f;
    return nullptr;
}

void syncSwipeMarks() {
    QQuickItem *panel = findKeyboardPanel();
    QQuickItem *vk = panel ? findItemOfClass(panel, "VirtualKeyboard") : nullptr;
    if (!vk || !vk->parentItem() || vk->property("_rmppMarks").toBool()) return;
    QQmlEngine *eng = qmlEngine(vk);
    if (!eng) eng = qmlEngine(panel);
    if (!eng) return;
    vk->setProperty("_rmppMarks", true);
    auto *ctx = new QQmlContext(eng->rootContext(), vk);
    ctx->setContextProperty(QStringLiteral("hangul"), g_state);
    QQmlComponent comp(eng);
    comp.setData(QByteArray(kMarkQml), QUrl(QStringLiteral("qrc:/hangul/SwipeMarks.qml")));
    QObject *o = comp.beginCreate(ctx);
    auto *marks = qobject_cast<QQuickItem *>(o);
    if (!marks) {
        for (const auto &e : comp.errors()) qWarning("[hangul] %s", qPrintable(e.toString()));
        delete o;
        return;
    }
    marks->setProperty("vk", QVariant::fromValue(vk));
    marks->setParentItem(vk->parentItem());
    marks->setParent(vk);
    comp.completeCreate();
    qWarning("[hangul] swipe marks added over the keyboard");
}

// ---- the language key and the bar for keyboards without the format bar ----
// One place for the language switch everywhere: a 한 / EN key over the keyboard's own globe key (bottom left;
// xochitl shows it when Language & keyboard has two or more layouts). The globe key would cycle only xochitl's
// layouts; this key cycles rmpp-lang's languages in Settings order and shows the current one. Without a globe key
// (one layout) the key sits just above the keys, at the right. Where the globe key is depends on the layout
// (measured on the Paper Pro, 1620 px keyboard, ko_KR / en_US and bg_BG): one key unit is about 1595 px divided by
// the widest alphabetic row (Shift and Backspace count 2 units), the bottom row is 11 units centred, so the globe
// key's centre is width / 2 - 5 units, 78 px above the bottom. layoutUnits() reads that row width from the layout.
//
// Keyboards opened without xochitl's format bar (rmpp-textobj's edit box, other add-ons' fields, dialogs) get a bar
// of the same height above the keys while the language needs it (conversion button and candidates, 옛 palette):
// hanja.cpp and the old palette attach to it as they attach to the format bar.
const char *kKeyboardQml = R"QML(
import QtQuick
Item {
    id: k
    property Item vk
    property Item bar                  // xochitl's format bar, once it exists
    property bool secret: false        // a passcode / PIN field has the focus
    property alias host: host
    readonly property real s: vk ? vk.width / 1620 : 1
    readonly property bool shown: !!vk && vk.visible && vk.height > 0 && !secret
    readonly property bool noBar: !(bar && bar.visible && bar.height > 0)
    readonly property bool globe: !!vk && (vk.languages || []).length > 1
    readonly property real unit: 1595 * s / ((vk && (hangul.layoutUnits || {})[vk.language]) || 11)
    x: vk ? vk.x : 0; y: vk ? vk.y : 0
    width: vk ? vk.width : 0; height: vk ? vk.height : 0
    z: 60

    // the bar for keyboards without the format bar
    Rectangle {
        id: host
        visible: k.shown && k.noBar && (!!hanja.available || !!hanja.open || !!hangul.old)
        width: parent.width
        height: k.bar && k.bar.height > 0 ? k.bar.height : 96 * k.s
        y: -height
        color: "black"
        MouseArea { anchors.fill: parent }   // taps on the bar stay on the bar
    }

    Rectangle {
        id: key
        visible: k.shown && !!hangul.enabled
        readonly property bool onGlobe: k.globe
        width: onGlobe ? 0.92 * k.unit : 76 * k.s; height: (onGlobe ? 104 : 56) * k.s; radius: 10 * k.s
        x: onGlobe ? k.width / 2 - 5 * k.unit - width / 2 : k.width - width - 24 * k.s
        y: onGlobe ? k.height - 78 * k.s - height / 2
                   : (host.visible ? -host.height : 0) - height - 12 * k.s
        color: onGlobe ? "black" : (hangul.label !== "EN" ? "white" : "black")
        border.color: onGlobe ? "black" : "white"; border.width: 2
        Text {
            anchors.centerIn: parent
            text: hangul.label || "EN"
            color: key.onGlobe || hangul.label === "EN" ? "white" : "black"
            font.pixelSize: (key.onGlobe ? 34 : 30) * k.s; font.bold: true
        }
        MouseArea { anchors.fill: parent; anchors.margins: -6; onClicked: hangul.command = "toggle#" + Date.now() }
    }
}
)QML";

QPointer<QQuickItem> g_keyboardOverlay;

// Width in key units of a layout's widest alphabetic row (keys 1, Shift / Backspace 2, or their "width"), following
// "inherits" for layouts without their own rows. 0 when the layout cannot be read.
double layoutUnits(const QString &lang, int depth = 0) {
    if (lang.isEmpty() || depth > 3) return 0;
    QFile f(QStringLiteral(":/misc/keyboards/") + lang + QStringLiteral("/keyboard_layout.json"));
    if (!f.open(QIODevice::ReadOnly)) return 0;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonArray rows = o.value(QStringLiteral("alphabetic")).toArray();
    if (rows.isEmpty()) return layoutUnits(o.value(QStringLiteral("inherits")).toString(), depth + 1);
    double widest = 0;
    for (const QJsonValue &r : rows) {
        double w = 0;
        for (const QJsonValue &kv : r.toArray()) {
            const QJsonObject key = kv.toObject();
            const QString sp = key.value(QStringLiteral("special")).toString();
            const double dflt = (sp == QLatin1String("shift") || sp == QLatin1String("backspace")) ? 2 : 1;
            w += key.value(QStringLiteral("width")).toDouble(dflt);
        }
        widest = qMax(widest, w);
    }
    return widest;
}

// Row widths of every layout the keyboard may show, for the QML (instant when the language changes).
void syncLayoutUnits(const QString &current) {
    QVariantMap m = g_state->value(QStringLiteral("layoutUnits")).toMap();
    QStringList want{current, g_latinLanguage, QStringLiteral("en_US")};
    for (const QString &code : rmpplang::inputCycle()) want << rmpplang::screenLayoutFor(code);
    bool changed = false;
    for (const QString &l : want) {
        if (l.isEmpty() || m.contains(l)) continue;
        const double u = layoutUnits(l);
        m.insert(l, u > 0 ? u : 11);
        qWarning("[hangul] layout %s: widest row %.1f units", qPrintable(l), u);
        changed = true;
    }
    if (changed) g_state->insert(QStringLiteral("layoutUnits"), m);
}

void syncKeyboardOverlay() {
    QQuickItem *panel = findKeyboardPanel();
    QQuickItem *vk = panel ? findItemOfClass(panel, "VirtualKeyboard") : nullptr;
    if (!vk || !vk->parentItem()) return;
    syncLayoutUnits(vk->property("language").toString());
    if (!g_keyboardOverlay) {
        QQmlEngine *eng = qmlEngine(vk);
        if (!eng) eng = qmlEngine(panel);
        if (!eng) return;
        auto *ctx = new QQmlContext(eng->rootContext(), vk);
        ctx->setContextProperty(QStringLiteral("hangul"), g_state);
        ctx->setContextProperty(QStringLiteral("hanja"), rmpplang::hanjaState());
        QQmlComponent comp(eng);
        comp.setData(QByteArray(kKeyboardQml), QUrl(QStringLiteral("qrc:/hangul/KeyboardOverlay.qml")));
        QObject *o = comp.beginCreate(ctx);
        auto *item = qobject_cast<QQuickItem *>(o);
        if (!item) {
            for (const auto &e : comp.errors()) qWarning("[hangul] %s", qPrintable(e.toString()));
            delete o;
            return;
        }
        item->setProperty("vk", QVariant::fromValue(vk));
        item->setParentItem(vk->parentItem());
        item->setParent(vk);
        comp.completeCreate();
        g_keyboardOverlay = item;
        qWarning("[hangul] language key and keyboard bar added over the keyboard");
    }
    QQuickItem *bar = nullptr;
    if (QQuickWindow *qw = vk->window()) bar = findByClassPrefix(qw->contentItem(), "FormatMenuVirtualKeyboard");
    if (g_keyboardOverlay->property("bar").value<QQuickItem *>() != bar)
        g_keyboardOverlay->setProperty("bar", QVariant::fromValue(bar));
    // never on the passcode / PIN screens (as rmpp-textobj: class names with Passcode, Pincode, PinKeyboard)
    bool secret = false;
    for (QWindow *w : QGuiApplication::allWindows()) {
        auto *qw = qobject_cast<QQuickWindow *>(w);
        if (!qw || !qw->isVisible()) continue;
        for (QQuickItem *i = qw->activeFocusItem(); i && !secret; i = i->parentItem()) {
            const QByteArray c = i->metaObject()->className();
            secret = c.contains("Passcode") || c.contains("Pincode") || c.contains("PinKeyboard");
        }
    }
    if (g_keyboardOverlay->property("secret").toBool() != secret) g_keyboardOverlay->setProperty("secret", secret);
}

void init() {
    auto *app = QCoreApplication::instance();
    auto *filter = new HangulFilter(app);
    g_hangul = filter;
    app->installEventFilter(filter);
    // Treat a Bluetooth/USB keyboard like the Type Folio: keys hidden, format bar kept.
    g_state = new QQmlPropertyMap(app);
    g_state->insert(QStringLiteral("korean"), false);
    g_state->insert(QStringLiteral("command"), QString());
    g_state->insert(QStringLiteral("enabled"), false);
    g_state->insert(QStringLiteral("label"), QStringLiteral("EN"));
    g_state->insert(QStringLiteral("old"), false);
    g_state->insert(QStringLiteral("caseless"), false);
    g_state->insert(QStringLiteral("userShift"), 0.0);
    g_state->insert(QStringLiteral("tick"), 0);
    QObject::connect(g_state, &QQmlPropertyMap::valueChanged, app, [](const QString &key, const QVariant &v) {
        if (key == QLatin1String("command") && v.toString().startsWith(QLatin1String("toggle"))) { rmpplang::cycleInput(); applyInput("indicator"); }
        if (key == QLatin1String("command") && v.toString().startsWith(QLatin1String("insert:")))
            insertOld(v.toString().mid(7).section(QLatin1Char('#'), 0, 0));
    });
    app->installEventFilter(new SwipeFilter(app));
    auto *timer = new QTimer(filter);
    QObject::connect(timer, &QTimer::timeout, filter, [] {
        // A language or keyboard turned off in Settings > Languages: currentInput() falls back to English.
        if (g_korean != composesHangul()
            || g_state->value(QStringLiteral("label")).toString() != rmpplang::inputLabel()
            || g_state->value(QStringLiteral("enabled")).toBool() != (rmpplang::inputCycle().size() > 1)
            || g_state->value(QStringLiteral("caseless")).toBool() != caselessInput()
            || g_state->value(QStringLiteral("old")).toBool()
                   != (composesHangul() && rmpplang::oldLetters(rmpplang::currentInput())))
            applyInput("settings");
        syncExternalKeyboard();
        followScreenLanguage();
        syncOldPalette();
        syncSwipeMarks();
        syncKeyboardOverlay();
    });
    timer->start(1500);
    qWarning("[hangul] filter installed");
}

} // namespace

void rmpplang::hangulInit() { init(); }
QObject *rmpplang::hangulState() { return g_state; }

// The bar over keyboards that have no format bar (see kKeyboardQml); nullptr until the keyboard was shown.
QQuickItem *rmpplang::keyboardBar() {
    return g_keyboardOverlay ? g_keyboardOverlay->property("host").value<QQuickItem *>() : nullptr;
}
