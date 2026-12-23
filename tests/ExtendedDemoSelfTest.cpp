#include <cassert>
#include <cstdio>
#include <filesystem>
#include <iostream>

#include "DemoData.h"
#include "ReportService.h"
#include "Storage.h"
#include "Studio.h"

namespace {

void testExtendedDemoLoadsOnceAndSurvivesSaveLoad() {
    Studio st;
    seedDemoData(st);
    seedDemoAccounts(st);
    const ExtendedSeedResult first = seedExtendedDemo(st);
    assert(first.added);
    assert(first.clients == 10 && first.engineers == 4 && first.producers == 3);
    assert(first.orders >= 35 && first.skipped == 0);
    assert(st.queries().clients().size() >= 13 && st.queries().engineers().size() >= 6 && st.queries().rooms().size() == 3);

    // Повторная загрузка ничего не добавляет
    const std::size_t clients = st.queries().clients().size();
    const ExtendedSeedResult second = seedExtendedDemo(st);
    assert(!second.added && st.queries().clients().size() == clients);

    // Склад запасного оборудования: по одной позиции каждого типа остаётся вне залов
    int spareMics = 0;
    for (const auto& e : st.queries().equipment())
        if (e.getModel().find("(резерв)") != std::string::npos && e.getType() == EquipmentType::MIC) ++spareMics;
    assert(spareMics >= 2);

    const std::string path = "extended_demo_test.dat";
    Storage::save(st, path);
    Studio loaded;
    Storage::load(loaded, path);
    assert(loaded.queries().clients().size() == st.queries().clients().size());
    assert(loaded.queries().orders().size() == st.queries().orders().size());
    assert(loaded.queries().sessions().size() == st.queries().sessions().size());
    std::remove(path.c_str());
}

}  // namespace

int main() {
    testExtendedDemoLoadsOnceAndSurvivesSaveLoad();
    std::cout << "ExtendedDemoSelfTest: OK\n";
    return 0;
}
