// The test host of tools/test_reg_number.py: src/LocoFix/reg_number.h alone, on a scratch key of HKEY_CURRENT_USER.
// Each case writes one value, reads it back through reg_number and prints "<case> <kind> <value>".
#include "../src/LocoFix/reg_number.h"

#include <cstdio>
#include <string>

namespace {

const char KEY[] = "SOFTWARE\\OpenLocolandTest\\reg_number";

void put_text(HKEY key, const char* name, const std::string& text) {
    RegSetValueExA(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(text.c_str()), static_cast<DWORD>(text.size() + 1));
}

const char* kind(RegNumberKind k) {
    return k == RegNumberKind::number ? "number" : k == RegNumberKind::missing ? "missing" : "not_number";
}

}  // namespace

int main() {
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, KEY, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key, nullptr) != ERROR_SUCCESS) {
        std::printf("no key\n");
        return 2;
    }
    put_text(key, "long", std::string(5000, '0') + "2");
    put_text(key, "long17", "00000000000000002");
    put_text(key, "empty", "");
    put_text(key, "spaced", " 2 ");
    put_text(key, "tabs", "\t3\t");
    put_text(key, "trailing", "2x");
    put_text(key, "leading", "1abc");
    put_text(key, "text", "abc");
    put_text(key, "inner", "1 2");
    put_text(key, "plus", "+2");
    put_text(key, "minus", "-1");
    put_text(key, "big", "99999999999");
    put_text(key, "intmax", "2147483647");
    put_text(key, "intmin", "-2147483648");
    put_text(key, "sign", "-");
    const DWORD dword = 3;
    RegSetValueExA(key, "dword", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&dword), sizeof dword);
    const BYTE binary[4] = {2, 0, 0, 0};
    RegSetValueExA(key, "binary", 0, REG_BINARY, binary, sizeof binary);
    const unsigned long long qword = 2;
    RegSetValueExA(key, "qword", 0, REG_QWORD, reinterpret_cast<const BYTE*>(&qword), sizeof qword);
    RegSetValueExA(key, "expand", 0, REG_EXPAND_SZ, reinterpret_cast<const BYTE*>("2"), 2);
    // a REG_SZ written without its NUL
    RegSetValueExA(key, "nonul", 0, REG_SZ, reinterpret_cast<const BYTE*>("12"), 2);
    RegCloseKey(key);

    const char* names[] = {"long", "long17", "empty", "spaced", "tabs", "trailing", "leading", "text", "inner", "plus",
                           "minus", "big", "intmax", "intmin", "sign", "dword", "binary", "qword", "expand", "nonul",
                           "absent"};
    for (const char* n : names) {
        const RegNumber r = reg_number(HKEY_CURRENT_USER, KEY, n);
        std::printf("%s %s %d\n", n, kind(r.kind), r.value);
    }
    const RegNumber nokey = reg_number(HKEY_CURRENT_USER, "SOFTWARE\\OpenLocolandTest\\no_such_key", "x");
    std::printf("nokey %s %d\n", kind(nokey.kind), nokey.value);
    RegDeleteKeyA(HKEY_CURRENT_USER, KEY);
    RegDeleteKeyA(HKEY_CURRENT_USER, "SOFTWARE\\OpenLocolandTest");
    return 0;
}
