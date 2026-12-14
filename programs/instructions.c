#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "instructions.h"
#include "vga.h"
#include "lcd_display.h"
#include "uart.h"
#include "framebuffer.h"
#include "sd_spi.h"
#include "filesystem.h"
#include "ff.h"

#define BUFFER_MAX_LENGTH 32
#define SLIDESHOW_DELAY_CYCLES 250000000u

static int has_bmp_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    if (dot == NULL) return 0;
    return (dot[1] == 'b' || dot[1] == 'B') &&
           (dot[2] == 'm' || dot[2] == 'M') &&
           (dot[3] == 'p' || dot[3] == 'P') &&
           dot[4] == '\0';
}

static void wait_5_seconds(void) {
    Timer0_Control_Register = 0x0;
    Timer0_Data_Register = SLIDESHOW_DELAY_CYCLES;
    Timer0_Control_Register = 0x1;
    while (Timer0_Data_Register != 0) {
    }
    Timer0_Control_Register = 0x0;
}

static void cmd_clear_colour(void) {
    char c1;
    printf("\r\nCOLOUR!\n(b)lue or (r)ed or (g)reen?\r\n= ");
    scanf("%c", &c1);
    switch (c1) {
        case 'b': fb_clear(FB_BLUE);  break;
        case 'r': fb_clear(FB_RED);   break;
        case 'g': fb_clear(FB_GREEN); break;
        default:  printf("\r\nInvalid choice."); break;
    }
}

static void cmd_slideshow(void) {
    printf("\r\nStarting BMP slideshow from SD root.");
    printf("\r\nReset the board to leave slideshow mode.");

    for (;;) {
        DIR dir;
        FILINFO fno;
        int shown = 0;
        FRESULT res = f_opendir(&dir, "/");
        if (res != FR_OK) {
            printf("\r\nf_opendir failed: %d (run 'm' first?)", res);
            wait_5_seconds();
            continue;
        }

        for (;;) {
            res = f_readdir(&dir, &fno);
            if (res != FR_OK || fno.fname[0] == '\0') break;
            if ((fno.fattrib & AM_DIR) || !has_bmp_ext(fno.fname)) continue;

            printf("\r\nSlide: %s", fno.fname);
            if (load_bmp_from_path(fno.fname) == 0) {
                shown = 1;
                wait_5_seconds();
            }
        }

        f_closedir(&dir);
        if (!shown) {
            printf("\r\nNo .bmp files found in /.");
            wait_5_seconds();
        }
    }
}

void Help(void) {
    char *banner = "\r\n----------------------------------------------------------------";
    printf(banner);
    printf("\r\n    Debugger Command Summary");
    printf(banner);
    printf("\r\n    c   Clear framebuffer to a colour");
    printf("\r\n    m   Mount SD card");
    printf("\r\n    l   List files in root directory");
    printf("\r\n    b   Load and display a .bmp file");
    printf("\r\n    s   Start looping .bmp slideshow");
    printf("\r\n    i   Show SD card info");
    printf("\r\n    d   Dump sector 0");
    printf("\r\n    h   Help menu");
    printf(banner);
}

void menu(void) {
    char c0;
    while (1) {
        FlushKeyboard();
        printf("\r\n$ ");
        scanf("%c", &c0);
        switch (c0) {
            case 'c': cmd_clear_colour(); break;
            case 'm': cmd_mount();        break;
            case 'i': cmd_card_info();    break;
            case 'l': cmd_list_dir();     break;
            case 'b': cmd_load_bmp();     break;
            case 's': cmd_slideshow();    break;
            case 'h': Help();             break;
            case 'd': cmd_dump_sector0(); break;
            default:
                printf("\r\nUnknown command...");
                Help();
                break;
        }
    }
}

int main(void)
{
    char *message1 = "Rip and tear,";
    char *message2 = "until it is done.";

    Initialize_LCD();
    Init_RS232();

    LCD_line0(message1);
    LCD_line1(message2);

    /* Initialize the dynamically allocated framebuffer. */

    printf("\r\nInitializing framebuffer...");

    int fb_rc = fb_init();

    if (fb_rc != 0) {

        printf(
            "\r\nFramebuffer initialization failed: %d",
            fb_rc
        );

        return -1;
    }

    printf("\r\nFramebuffer initialized.");

    printf(
        "\r\nCPU framebuffer address: 0x%08lx",
        (unsigned long)(uintptr_t)fb_pixels()
    );

    printf(
        "\r\nSDRAM framebuffer offset: 0x%08lx",
        (unsigned long)VGA_FB_BASE
    );

    printf(
        "\r\nFramebuffer size: %u bytes",
        (unsigned)FB_SIZE_BYTES
    );

    /* Existing timer initialization. */

    Timer0_Control_Register = 0x0;
    Timer0_Data_Register    = 50000000;
    Timer0_Control_Register = 0x00000003;

    /* Existing SD card initialization. */

    printf("\r\nInitializing SD card...");

    int sd_rc = sd_init();

    if (sd_rc != SD_OK) {

        printf("\r\nsd_init failed: %d", sd_rc);
        printf("\r\nCheck wiring, power, card insertion.");
        printf("\r\nContinuing with menu (use 'm' to retry).");

    } else {

        init_filesystem();
    }

    fb_clear(FB_BLACK);

    printf("\r\nWelcome to DOOM!\r\n");

    menu();

    return 0;
}
