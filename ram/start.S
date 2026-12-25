.section .entry,"ax"
.global ram_entry
.align 4
ram_entry:
  rsil a2, 5
  movi a1, 0x3ffdc000
  movi a0, 0
  call8 lcd_test
1: j 1b
