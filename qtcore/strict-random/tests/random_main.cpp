// Ordinary system-random API availability test; never print any generated data.
#include <QtCore/QRandomGenerator>
#include <dunit/main-stack.h>
#include <array>
#include <cstdio>
DUNIT_REQUEST_MAIN_STACK_BYTES(DUNIT_MAIN_STACK_MAX);
int main() {
    std::array<quint32,129> values{};
    values.fill(0x5a5a5a5aU);
    std::puts("[QT-STRICT-RANDOM] requesting 129 words from native system entropy");
    std::fflush(stdout);
    QRandomGenerator::system()->fillRange(values.data(), values.size());
    bool changed=false;
    for (auto v: values) changed |= (v != 0x5a5a5a5aU);
    if (!changed) return 2;
    std::puts("[QT-STRICT-RANDOM] complete native system entropy request");
    std::fflush(stdout);
    return 0;
}
