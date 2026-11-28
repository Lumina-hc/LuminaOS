#include <kernel/system.h>
#include <kernel/io.h>
#include <kernel/gfx.h>

static void cpu_halt(void)
{
    __asm__ volatile ("cli; hlt");
}

static void sys_delay_ms(void)
{

    for (volatile int i = 0; i < 1000000; i++) ;
}

void system_halt(void)
{
    gfx_begin();
    gfx_fill_rect(0, 0, gfx_width(), gfx_height(), 0x000000);
    gfx_draw_text(gfx_width() / 2 - 70, gfx_height() / 2 - 8, "System halted", 0xFFFFFF, 0x000000);
    gfx_flush();



    outw(0x604, (0 << 10) | (1 << 13));
    sys_delay_ms();


    outw(0x604, (5 << 10) | (1 << 13));
    sys_delay_ms();


    cpu_halt();
}

void system_reboot(void)
{
    uint8_t good = 0x02;
    while (good & 0x02)
        good = inb(0x64);
    outb(0x64, 0xFE);

    outb(0xCF9, 0x06);
    sys_delay_ms();

    outb(0xCF9, 0x0E);
    cpu_halt();
}
