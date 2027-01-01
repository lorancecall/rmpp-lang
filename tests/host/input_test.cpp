// Typing tests for the input methods, run by run.sh on a PC. Each check types as the on-screen keyboard does
// (one-letter commits) or as a hardware keyboard does (key events) and compares the field's text.
#include "lang.h"
#include <QtCore/QEventLoop>
#include <QtCore/QFile>
#include <QtCore/QTimer>
#include <QtGui/QGuiApplication>
#include <QtGui/QInputMethodEvent>
#include <QtGui/QKeyEvent>
#include <QtQml/QQmlComponent>
#include <QtQml/QQmlEngine>
#include <QtQml/QQmlPropertyMap>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <cstdio>

namespace {
int g_failed = 0, g_passed = 0;

void spin(int ms) { QEventLoop l; QTimer::singleShot(ms, &l, &QEventLoop::quit); l.exec(); }
QObject *field() { return QGuiApplication::focusObject(); }
QString text() { return field()->property("text").toString(); }

void commit(const QString &s) { QInputMethodEvent e; e.setCommitString(s); QCoreApplication::sendEvent(field(), &e); }
void type(const QString &letters) { for (QChar c : letters) commit(QString(c)); }
void key(int k, Qt::KeyboardModifiers m = Qt::NoModifier, const QString &t = {}) {
    QKeyEvent press(QEvent::KeyPress, k, m, t), release(QEvent::KeyRelease, k, m, t);
    QCoreApplication::sendEvent(field(), &press);
    QCoreApplication::sendEvent(field(), &release);
}
void fill(const QString &s, int cur = -1) {
    key(Qt::Key_Escape);                      // closes the bar
    field()->setProperty("text", QString());
    commit(QStringLiteral("  "));             // ends the syllable being composed
    field()->setProperty("text", s);
    field()->setProperty("cursorPosition", cur < 0 ? int(s.size()) : cur);
}

QString printable(const QString &s) {
    QString o;
    for (QChar c : s) o += c.unicode() < 0x20 ? QStringLiteral("<%1>").arg(int(c.unicode())) : QString(c);
    return o;
}
void check(const char *what, const QString &got, const QString &want) {
    const bool ok = got == want;
    ++(ok ? g_passed : g_failed);
    printf("%s  %s: \"%s\"", ok ? "ok  " : "FAIL", what, qPrintable(printable(got)));
    if (!ok) printf(", expected \"%s\"", qPrintable(printable(want)));
    printf("\n");
    fflush(stdout);
}
void check(const char *what, bool ok) { check(what, ok ? QStringLiteral("yes") : QStringLiteral("no"), QStringLiteral("yes")); }

QQmlPropertyMap *bar() { return qobject_cast<QQmlPropertyMap *>(rmpplang::hanjaState()); }
bool barOpen() { return bar()->value(QStringLiteral("open")).toBool(); }
void command(const char *verb) {              // what a tap on the bar does
    static int n = 0;
    const QString cmd = QStringLiteral("%1#%2").arg(QLatin1String(verb)).arg(++n);
    bar()->insert(QStringLiteral("command"), cmd);
    emit bar()->valueChanged(QStringLiteral("command"), cmd);
}

void setup(const QByteArray &conf, const char *input) {
    QFile f(QStringLiteral(TEST_CONF));
    if (!f.open(QIODevice::WriteOnly)) qFatal("cannot write %s", TEST_CONF);
    f.write("languages=en,ko,ja,ru,bg,zh\nkeyboard.ja=1\nkeyboard.zh=1\n" + conf);
    f.close();
    spin(3200);                               // the add-on polls its settings every 1.5 s
    rmpplang::setInput(QLatin1String(input));
    spin(1700);
    printf("-- %s %s\n", input, conf.trimmed().constData());
    check("input language", rmpplang::currentInput(), QLatin1String(input));
}

void testHangul() {
    setup("method.ko=modern\n", "ko");
    const struct { const char *typed, *want; } rows[] = {
        {"ㅇㅓㄸ", "어ㄸ"}, {"ㅇㅓㄸㅓㅎㄱㅔ", "어떻게"}, {"ㅇㅗㅃ ", "오ㅃ "}, {"ㅇㅗㅃㅏ", "오빠"}, {"ㄱㅏㅉㅉ", "가ㅉㅉ"},
        {"ㄱㅏㄲ", "갂"}, {"ㅇㅣㅆㄷㅏ", "있다"}, {"ㄷㅏㄹㄱ", "닭"}, {"ㄷㅏㄹㄱㅣ", "달기"}};
    for (const auto &r : rows) { fill({}); type(QString::fromUtf8(r.typed)); check(r.typed, text(), QString::fromUtf8(r.want)); }

    setup("method.ko=old\n", "ko");
    const auto old = [](const char *typed, const QString &want) { fill({}); type(QString::fromUtf8(typed)); check(typed, text(), want); };
    old("ㄱㅏㅿ", QStringLiteral("\u1100\u1161\u11EB"));
    old("ㄱㅏㆁ", QStringLiteral("\u1100\u1161\u11F0"));
    old("ㄱㅏㆆ", QStringLiteral("\u1100\u1161\u11F9"));
    old("ㄱㅏㅸ", QStringLiteral("\u1100\u1161\u11E6"));
    old("ㄱㅏㅱ", QStringLiteral("\u1100\u1161\u11E2"));
    old("ㄱㅏㆄ", QStringLiteral("\u1100\u1161\u11F4"));
    old("ㄱㅏㄹㆆ", QStringLiteral("\u1100\u1161\u11D9"));
    old("ㄱㅏㄹㅿ", QStringLiteral("\u1100\u1161\u11D7"));
    old("ㅅㆍㄹ", QStringLiteral("\u1109\u119E\u11AF"));
    old("ㅂㅅㄱㅜㄹ", QStringLiteral("\u1122\u116E\u11AF"));
    old("ㄱㅏㆅ", QStringLiteral("가ㆅ"));     // initials only
    old("ㄱㅏㅹ", QStringLiteral("가ㅹ"));
    old("ㄱㅏㄸ", QStringLiteral("가ㄸ"));
}

void testBar() {
    setup("method.ko=modern\n", "ko");
    fill(QStringLiteral("우리 대한"));
    command("convert"); check("bar opens", barOpen());
    command("pick:0");
    check("pick", text(), QStringLiteral("우리 大寒"));

    fill(QStringLiteral("우리 대한"));
    command("convert");
    type(QStringLiteral("ㅁㅣㄴ")); check("typing closes the bar", !barOpen());
    command("pick:0"); check("pick after typing", text(), QStringLiteral("우리 대한민"));

    fill(QStringLiteral("나는 대한"));
    command("convert");
    field()->setProperty("cursorPosition", 2);
    command("pick:0"); check("pick after moving the cursor", text(), QStringLiteral("나는 대한"));
    check("the stale bar closes", !barOpen());

    fill(QStringLiteral("우리 대한"));
    command("convert");
    key(Qt::Key_1, {}, QStringLiteral("1"));
    check("key 1 picks", text(), QStringLiteral("우리 大寒"));
}

void testLayouts() {
    setup({}, "ru");
    const auto hw = [](const char *what, int k, Qt::KeyboardModifiers m, const char *t, const char *want) {
        fill({}); key(k, m, QString::fromUtf8(t)); check(what, text(), QString::fromUtf8(want));
    };
    hw("ru /", Qt::Key_Slash, {}, "/", ".");
    hw("ru Shift+/", Qt::Key_Question, Qt::ShiftModifier, "?", ",");
    hw("ru .", Qt::Key_Period, {}, ".", "ю");
    hw("ru q", Qt::Key_Q, {}, "q", "й");
    setup("method.bg=bds\n", "bg");
    hw("bg =", Qt::Key_Equal, {}, "=", ".");
    hw("bg q", Qt::Key_Q, {}, "q", ",");
    hw("bg ]", Qt::Key_BracketRight, {}, "]", ";");
}

void testJapaneseAndChinese() {
    setup("method.ja=hangul\n", "ja");
    fill(QStringLiteral("니혼고"));
    command("convert"); check("ja Hangul: bar opens", barOpen());
    check("ja Hangul: 日本語 offered", bar()->value(QStringLiteral("cands")).toString().contains(QStringLiteral("日本語")));
    setup("method.ja=romaji\n", "ja");
    fill(QStringLiteral("nihongo"));
    commit(QStringLiteral(" ")); check("ja romaji: Space converts", barOpen());
    check("ja romaji: 日本語 offered", bar()->value(QStringLiteral("cands")).toString().contains(QStringLiteral("日本語")));
    setup("method.zh=pinyin\n", "zh");
    fill(QStringLiteral("zhongguo"));
    commit(QStringLiteral(" ")); check("zh pinyin: Space converts", barOpen());
    commit(QStringLiteral(" ")); check("zh pinyin: Space picks", text(), QStringLiteral("中国"));
    fill(QStringLiteral("zhongguo"));
    commit(QStringLiteral(" "));
    field()->setProperty("cursorPosition", 0);
    commit(QStringLiteral(" ")); check("zh pinyin: Space after moving the cursor", text(), QStringLiteral(" zhongguo"));
}
} // namespace

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QQmlEngine engine;
    for (const char *item : {"TextEdit", "TextInput"}) {
        QQmlComponent c(&engine);
        c.setData(QByteArray("import QtQuick\nWindow { width: 600; height: 400; visible: true; ") + item
                  + " { focus: true; width: 500; height: 100 } }", QUrl());
        auto *w = qobject_cast<QQuickWindow *>(c.create());
        if (!w) { printf("%s\n", qPrintable(c.errorString())); return 1; }
        w->requestActivate();
        spin(1800);
        if (!field()) { printf("no focus\n"); return 1; }
        printf("==== %s\n", item);
        if (barOpen()) {                      // opened in the field of the last round, which is gone
            command("pick:0");
            check("pick after the field is gone", text(), QString());
        }
        testHangul();
        testBar();
        testLayouts();
        testJapaneseAndChinese();
        setup("method.ko=modern\n", "ko");
        fill(QStringLiteral("우리 대한"));
        command("convert");
        delete w;
    }
    printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
