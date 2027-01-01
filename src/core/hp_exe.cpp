#include "core/hp_exe.hpp"

// The same words on both: the game's 32 bits and the tests' 64
asm(".text\n"
    ".globl uagfx_hp_share\n"
    "uagfx_hp_share:\n"
    "    testl %ecx, %ecx\n"
    "    jz 1f\n"
    "    idivl %ecx\n"
    "    cmpl $25, %eax\n"
    "    ret\n"
    "1:  movl $100, %eax\n"
    "    cmpl $25, %eax\n"
    "    ret\n");
