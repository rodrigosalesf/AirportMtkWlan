#include "../../include/Mt7921Recovery.hpp"
#include <cassert>
using namespace Mt7921Recovery;

struct Pci {
    unsigned id = 0x796114c3, cmd = 6, writes = 0;
    bool gone = false, stuck = false;
    bool isInactive() { return gone; }
    unsigned configRead32(unsigned offset) { assert(!offset); return id; }
    unsigned configRead16(unsigned offset) { assert(offset == 4); return cmd; }
    void setMemoryEnable(bool on) { assert(on); ++writes; if (!stuck) cmd |= 2; }
    void setBusMasterEnable(bool on) { assert(on); ++writes; if (!stuck) cmd |= 4; }
    bool check() { return ready(*this, 4, 2, 4); }
};

int main() {
    static_assert(targetPci(0x14c3, 0x7961), "MT7921");
    static_assert(!targetPci(0x14c3, 0x7922), "exclude MT7922");
    static_assert(!targetPci(0x14c3, 0x7920), "exclude MT7920");
    Pci p;
    assert(p.check() && !p.writes);
    p.cmd = 1;
    assert(p.check() && p.cmd == 7 && p.writes == 2);
    p.stuck = true;
    p.cmd = 2;
    assert(!p.check() && p.writes == 3);
    p.cmd = 0xffff;
    assert(!p.check() && p.writes == 3);
    p.cmd = 0;
    p.id = 0xffffffff;
    assert(!p.check() && p.writes == 3);
    p.id = 0x796114c3;
    p.gone = true;
    assert(!p.check() && p.writes == 3);

    auto simulate = [](unsigned vid, unsigned pid, unsigned foundAt, unsigned unplug,
                       bool expected, unsigned scans, unsigned delay) {
        unsigned n = 0, elapsed = 0;
        bool ok = waitForHci(vid, pid, [&]{ return elapsed < unplug; },
            [&]{ return ++n == foundAt; }, [&](unsigned ms){ elapsed += ms; });
        assert(ok == expected && n == scans && elapsed == delay);
    };
    simulate(0x04ca, 0x3802, 1, 100, true, 1, 0);
    simulate(0x04ca, 0x3802, 3, 100, true, 3, 30);
    simulate(0x04ca, 0x3802, 4, 100, true, 4, 70);
    simulate(0x04ca, 0x3802, 5, 100, false, 4, 70);
    simulate(0x04ca, 0x3802, 2, 10, false, 1, 10);
    simulate(0x04ca, 0x3802, 1, 0, false, 0, 0);
    simulate(0x0489, 0xe0cd, 2, 100, false, 1, 0);
    simulate(0x04ca, 0x3803, 2, 100, false, 1, 0);
}
