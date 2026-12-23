#include "shutdown.hpp"
#include <cassert>
int main() {
 ReleaseGate gate;
 for(unsigned t=0;t<5000;t+=10)assert(!gate.update(true,t));
 assert(!gate.update(false,5000));
 assert(!gate.update(false,5099));
 assert(!gate.update(true,5100));
 assert(!gate.update(false,5120));
 assert(gate.update(false,5220));
 ReleaseGate rollover;
 assert(!rollover.update(false,UINT32_MAX-49));
 assert(rollover.update(false,50));
}
