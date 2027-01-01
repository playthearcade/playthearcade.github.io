// Where the Wii starts a channel: physical 0x3400, with address translation off. Turn on the usual memory map, then go to
// the program. (The Homebrew Channel never comes through here: it jumps straight to the program.)
  .section .stub, "ax"
  .globl _stub
_stub:
  isync
  li 0, 0
  // translation off, floating point on
  li 3, 0x2000
  mtmsr 3
  isync
  mtspr 536, 0; mtspr 538, 0; mtspr 540, 0; mtspr 542, 0       // dbat0-3 upper
  mtspr 528, 0; mtspr 530, 0; mtspr 532, 0; mtspr 534, 0       // ibat0-3 upper
  // the Wii's four extra pairs, and the switch that turns them on
  lis 3, 0x8200
  mtspr 1011, 3
  isync
  mtspr 568, 0; mtspr 570, 0; mtspr 572, 0; mtspr 574, 0       // dbat4-7 upper
  mtspr 560, 0; mtspr 562, 0; mtspr 564, 0; mtspr 566, 0       // ibat4-7 upper
  isync
  lis 3, 0x8000
  mtsr 0, 3; mtsr 1, 3; mtsr 2, 3; mtsr 3, 3; mtsr 4, 3; mtsr 5, 3; mtsr 6, 3; mtsr 7, 3
  mtsr 8, 3; mtsr 9, 3; mtsr 10, 3; mtsr 11, 3; mtsr 12, 3; mtsr 13, 3; mtsr 14, 3; mtsr 15, 3
  isync
  // 0x80000000 cached -> MEM1
  li 3, 2; lis 4, 0x8000; ori 4, 4, 0x1fff
  mtspr 537, 3; mtspr 536, 4; mtspr 529, 3; mtspr 528, 4
  // 0xC0000000 uncached -> MEM1
  li 3, 0x2a; lis 4, 0xc000; ori 4, 4, 0x1fff
  mtspr 539, 3; mtspr 538, 4
  // 0x90000000 cached -> MEM2
  lis 3, 0x1000; ori 3, 3, 2; lis 4, 0x9000; ori 4, 4, 0x1fff
  mtspr 569, 3; mtspr 568, 4; mtspr 561, 3; mtspr 560, 4
  // 0xD0000000 uncached -> MEM2
  lis 3, 0x1000; ori 3, 3, 0x2a; lis 4, 0xd000; ori 4, 4, 0x1fff
  mtspr 571, 3; mtspr 570, 4
  isync
  // translation on, and off we go
  lis 3, __app_start@h
  ori 3, 3, __app_start@l
  mtsrr0 3
  li 3, 0x2030
  mtsrr1 3
  rfi
