// Host self-test: g++ -std=c++17 host_selftest.cpp -o /tmp/st && /tmp/st
// Expected values were produced by compiling the receiver repo's own include/link_protocol.h.
#include <stdio.h>
#include <string.h>
#include "src/link_compat.h"
int main() {
  LinkParams l;
  deriveLinkParams(0x5EED1234UL, l);
  const uint8_t addr[5] = {0x72, 0x38, 0x8C, 0xC2, 0x69};
  CommandPacket p = {};
  p.seq = 7; p.speed = 50; p.turn = -50; p.flags = 1;
  sealCommandPacket(p, l);
  const uint8_t pkt[8] = {0x9E, 0x55, 0x07, 0x00, 0x32, 0xCE, 0x01, 0xC2};
  bool ok = !memcmp(l.address, addr, 5) && l.idTag == 0x559E && l.key == 0xC9 && !memcmp(&p, pkt, 8);
  puts(ok ? "host_selftest OK" : "host_selftest FAIL");
  return ok ? 0 : 1;
}
