#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "instructions.h"
#include "lcd_display.h"
#include "uart.h"
#include "framebuffer.h"
#include "sd_spi.h"
#include "filesystem.h"
#include "ff.h"
#define EMBEDDED_CLI_IMPL
#include "embedded_cli.h"

#define BUFFER_MAX_LENGTH 32
#define SLIDESHOW_DELAY_CYCLES 250000000u
#define CLI_BUFFER_SIZE 4096

static CLI_UINT cli_buffer[
    BYTES_TO_CLI_UINTS(CLI_BUFFER_SIZE)
];

static EmbeddedCli *cli = NULL;

static void cli_write_char(EmbeddedCli *instance, char c)
{
    (void)instance;

    _putch((uint8_t)c);
}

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

static void cli_cmd_slideshow(
    EmbeddedCli *instance,
    char *args,
    void *context)
{
    (void)instance;
    (void)args;
    (void)context;

    cmd_slideshow();
}

static void cli_cmd_mount(
    EmbeddedCli *instance,
    char *args,
    void *context)
{
    (void)instance;
    (void)args;
    (void)context;

    cmd_mount();
}

static void cli_cmd_ls(
    EmbeddedCli *instance,
    char *args,
    void *context)
{
    (void)instance;
    (void)args;
    (void)context;

    cmd_list_dir();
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

static int cli_init(void)
{
    EmbeddedCliConfig *config =
        embeddedCliDefaultConfig();

    config->invitation         = "rvmon> ";
    config->rxBufferSize       = 128;
    config->cmdBufferSize      = 128;
    config->historyBufferSize  = 512;
    config->maxBindingCount    = 32;
    config->enableAutoComplete = false;

    config->cliBuffer     = cli_buffer;
    config->cliBufferSize = sizeof(cli_buffer);

    cli = embeddedCliNew(config);

    if (cli == NULL)
        return -1;

    cli->writeChar = cli_write_char;

    /* Register slideshow command */

    if (!embeddedCliAddBinding(cli, (CliCommandBinding){
        .name         = "slideshow",
        .help         = "Display BMP slideshow from SD card",
        .tokenizeArgs = false,
        .context      = NULL,
        .binding      = cli_cmd_slideshow
    }))
        return -1;

    /* Register mount command */

    if (!embeddedCliAddBinding(cli, (CliCommandBinding){
        .name         = "mount",
        .help         = "Mount SD card",
        .tokenizeArgs = false,
        .context      = NULL,
        .binding      = cli_cmd_mount
    }))
        return -1;

    /* Register ls command */

    if (!embeddedCliAddBinding(cli, (CliCommandBinding){
        .name         = "ls",
        .help         = "List files on SD card",
        .tokenizeArgs = false,
        .context      = NULL,
        .binding      = cli_cmd_ls
    }))
        return -1;

    return 0;
}

static void cli_run(void)
{
    while (1) {

        if (kbhit()) {

            char c = (char)_getch();

            embeddedCliReceiveChar(cli, c);
        }

        embeddedCliProcess(cli);
    }
}

int main(void)
{
    Init_RS232();

    _puts("\n");
    _puts("====================================\n");
    _puts("       RVMon Bootloader v0.1.0\n");
    _puts("====================================\n");
    _puts(" CPU: RV32I @ 50 MHz\n");
    _puts(" ROM: 128 KiB\n");
    _puts(" RAM: 64 MiB\n");
    _puts("====================================\n");

    /* Initialize LCD */

    Initialize_LCD();

    LCD_line0("RISC-V Computer");
    LCD_line1("Bootloader");

    /* Initialize framebuffer */

    _puts("Initializing framebuffer...\n");

    int fb_rc = fb_init();

    if (fb_rc != 0) {
        _printf("Framebuffer initialization failed: %d\n",
                fb_rc);
        return -1;
    }

    fb_clear(FB_BLACK);

    _puts("Framebuffer initialized.\n");

    /* Initialize timer */

    Timer0_Control_Register = 0x0;
    Timer0_Data_Register    = 50000000;
    Timer0_Control_Register = 0x3;

    /* Initialize SD card */

    _puts("Initializing SD card...\n");

    int sd_rc = sd_init();

    if (sd_rc != SD_OK) {

        _printf("SD initialization failed: %d\n", sd_rc);
        _puts("Use 'mount' to retry.\n");

    } else {

        init_filesystem();
    }

    /* Initialize command-line interface */

    if (cli_init() != 0) {

        _puts("CLI initialization failed.\n");

        while (1);
    }

    _puts("\nType 'help' for available commands.\n\n");

    /* Enter bootloader console */

    cli_run();

    return 0;
}
