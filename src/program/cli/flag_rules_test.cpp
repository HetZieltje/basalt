// src/program/cli/flag_rules_test.cpp - the shared flag rules (no GPU).
#include "basalt/program/flag_rules.hpp"

#include <cstdio>

using namespace basalt::program;

int main() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("%-60s %s\n", what, ok ? "ok" : "FAIL");
        failures += !ok;
    };
    for (bool serve : {false, true})
        for (bool pooled : {false, true})
            check(resolve_batch_slots(1, serve, pooled) == resolve_batch_slots(0, serve, pooled),
                  "--max-running 1 resolves as unset");
    check(resolve_batch_slots(0, true, true) == 1, "unset, served, pooled: one slot");
    check(resolve_batch_slots(0, true, false) == 0, "unset, served, not pooled: the solo session");
    check(resolve_batch_slots(0, false, true) == 0, "unset, not served: no slots");
    check(resolve_batch_slots(2, true, false) == 2 && resolve_batch_slots(64, true, true) == 64, "2 or more are that many slots");
    // --vram-reserve-mib: one rule, a model's default and floor, a 256 MiB minimum
    using How = VramReserve::How;
    {
        const VramReserve r = resolve_vram_reserve(false, 700, 1024, 0);
        check(r.mib == 1024 && r.how == How::Default, "unset: the model's default spare, whatever the option's value");
    }
    check(resolve_vram_reserve(true, 500, 1024, 0).mib == 500 && resolve_vram_reserve(true, 500, 1536, 0).mib == 500,
          "given 500: kept on models with a larger default");
    check(resolve_vram_reserve(true, 0, 1024, 0).mib == kVramReserveFloorMib &&
              resolve_vram_reserve(true, 0, 1024, 0).how == How::Raised,
          "given 0: raised to the 256 MiB floor");
    check(resolve_vram_reserve(true, 4096, 1024, 128).mib == 4096, "given above the default: kept");
    {
        const VramReserve r = resolve_vram_reserve(true, 0, 1024, 128);
        check(r.mib == 256 && r.how == How::Raised && r.asked == 0 && r.floor == 256,
              "given 0 under a floor of 128: the 256 MiB arg floor wins");
    }
    check(resolve_vram_reserve(true, 128, 1024, 128).how == How::Raised && resolve_vram_reserve(true, 128, 1024, 128).mib == 256,
          "given at the model's floor but under 256: raised to 256");
    check(resolve_vram_reserve(true, 256, 1024, 128).how == How::Given && resolve_vram_reserve(true, 256, 1024, 128).mib == 256,
          "given at 256: kept as given");
    check(resolve_vram_reserve(true, -5, 1024, 0).mib == kVramReserveFloorMib, "given negative: the floor");
    check(resolve_vram_reserve(false, 0, 0, 512).mib == 512, "a default under a model floor of 512: the model's floor");
    check(resolve_vram_reserve(false, 0, 0, 0).mib == kVramReserveFloorMib, "a default of 0: the 256 MiB arg floor");
    check(resolve_vram_reserve(true, 500, 1024, 256).mib == 500, "Jay's 500 clears a 256 floor");
    check(vram_reserve_line(resolve_vram_reserve(true, 500, 1024, 0)) == "500 MiB (--vram-reserve-mib)", "log line, given");
    check(vram_reserve_line(resolve_vram_reserve(false, 0, 1024, 0)) == "1024 MiB (the model's default)", "log line, default");
    check(vram_reserve_line(resolve_vram_reserve(true, 0, 1024, 128)) ==
              "256 MiB (--vram-reserve-mib 0 is below the 256 MiB minimum, raised to it)",
          "log line, given under the arg floor names the flag");
    check(vram_reserve_line(resolve_vram_reserve(false, 0, 0, 512)) ==
              "512 MiB (the model's default, raised to the 512 MiB this model needs)",
          "log line, unset under a model floor names the model");
    check(vram_reserve_line(resolve_vram_reserve(false, 0, 0, 0)) == "256 MiB (the model's default, raised to the 256 MiB minimum)",
          "log line, unset under the arg floor names no flag");
    check(vram_reserve_line(resolve_vram_reserve(true, 100, 1024, 512)) ==
              "512 MiB (--vram-reserve-mib 100 is below the 512 MiB this model needs, raised to it)",
          "log line, a model floor above the minimum is the model's");
    check(resolve_vram_reserve(true, 255, 1024, 0).mib == kVramReserveFloorMib, "given 255: raised to the floor");
    check(resolve_vram_reserve(true, 0, 1024, 1412).floor == 1412 &&
              resolve_vram_reserve(true, 0, 1024, 1412).arg_floor == false,
          "a model floor above the minimum is kept as the model's");
    const std::string reserve = "With --expert-cache auto, try raising --vram-reserve-mib";
    check(low_vram_advice(0) == reserve && low_vram_advice(1) == reserve, "solo and pooled single slot: reserve advice only");
    check(low_vram_advice(2) == "With 2 slots loaded, try --max-running 1 first. " + reserve, "two slots: suggest one first");
    check(low_vram_advice(3) == "With 3 slots loaded, try --max-running 2 first. " + reserve, "three slots: suggest two first");
    return failures != 0;
}
