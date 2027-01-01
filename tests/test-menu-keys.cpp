// Which key presses are a menu's shortcut (src/compositor/menu-keys/).

#include <QtTest>

#include "key-combination.hpp"

using namespace menu_keys;

class TestMenuKeys : public QObject
{
    Q_OBJECT

  private slots:
    void lettersCountInEitherCase()
    {
        const auto save = read_combination({"Control", "S"});
        QVERIFY(save);
        QVERIFY(is_pressed(*save, CONTROL, XKB_KEY_s, XKB_KEY_s));
        QVERIFY(is_pressed(*save, CONTROL, XKB_KEY_s, XKB_KEY_S)); // Caps Lock
    }

    void everyModifierCounts()
    {
        const auto save = read_combination({"Control", "S"});
        QVERIFY(!is_pressed(*save, 0, XKB_KEY_s, XKB_KEY_s));
        QVERIFY(!is_pressed(*save, CONTROL | SHIFT, XKB_KEY_s, XKB_KEY_S));
        const auto save_as = read_combination({"Shift", "Control", "S"});
        QVERIFY(is_pressed(*save_as, CONTROL | SHIFT, XKB_KEY_s, XKB_KEY_S));
        QVERIFY(!is_pressed(*save_as, CONTROL, XKB_KEY_s, XKB_KEY_s));
    }

    void aSignIsFoundWhereverTheLayoutHasIt()
    {
        const auto help = read_combination({"Control", "?"});
        QVERIFY(is_pressed(*help, CONTROL | SHIFT, XKB_KEY_slash, XKB_KEY_question));
        QVERIFY(!is_pressed(*help, CONTROL, XKB_KEY_slash, XKB_KEY_slash));
        QVERIFY(!is_pressed(*help, CONTROL | ALT | SHIFT, XKB_KEY_slash, XKB_KEY_question));
    }

    void namedKeys()
    {
        QCOMPARE(read_combination({"Control", "Backspace"})->key, xkb_keysym_t(XKB_KEY_BackSpace));
        QCOMPARE(read_combination({"F5"})->key, xkb_keysym_t(XKB_KEY_F5));
        QCOMPARE(read_combination({"Control", "plus"})->key, xkb_keysym_t(XKB_KEY_plus));
        QCOMPARE(read_combination({"Control", "+"})->key, xkb_keysym_t(XKB_KEY_plus));
        QCOMPARE(read_combination({"Alt", "Left"})->key, xkb_keysym_t(XKB_KEY_Left));
        QVERIFY(!read_combination({"Control"}));
        QVERIFY(!read_combination({"Control", "no such key"}));
    }
};

QTEST_APPLESS_MAIN(TestMenuKeys)
#include "test-menu-keys.moc"
