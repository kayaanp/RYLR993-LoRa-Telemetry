
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_err.h"

#define RYLR_UART       UART_NUM_2
#define RYLR_TX_PIN     17
#define RYLR_RX_PIN     16
#define RYLR_BAUD       9600

#define MY_ADDRESS      1
#define RX_ADDRESS      2
#define TOTAL_PACKETS   100
#define INTERVAL_MS     1000

static void rylr_init(void)
{
    uart_config_t cfg = {
        .baud_rate = RYLR_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };

    ESP_ERROR_CHECK(uart_driver_install(
        RYLR_UART, 4096, 4096, 0, NULL, 0));

    ESP_ERROR_CHECK(uart_param_config(RYLR_UART, &cfg));

    ESP_ERROR_CHECK(uart_set_pin(
        RYLR_UART, RYLR_TX_PIN, RYLR_RX_PIN,
        UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}

static void send_command(const char *cmd)
{
    char buf[256];
    int n = snprintf(buf, sizeof(buf), "%s\r\n", cmd);

    if (n > 0 && n < sizeof(buf)) {
        uart_write_bytes(RYLR_UART, buf, n);
    }
}

static void read_responses(int wait_ms)
{
    uint8_t buf[512];

    int n = uart_read_bytes(
        RYLR_UART, buf, sizeof(buf) - 1,
        pdMS_TO_TICKS(wait_ms));

    if (n > 0) {
        buf[n] = '\0';
        printf("RYLR UART response: %s\n", (char *)buf);
    }
}

static void configure_rylr(void)
{
    printf("\nSetting proprietary LoRa mode...\n");

    send_command("AT+OPMODE=1");
    vTaskDelay(pdMS_TO_TICKS(500));
    read_responses(300);

    // OPMODE changes can require a module reset.
    printf("Sending reset command ATZ...\n");
    send_command("ATZ");
    vTaskDelay(pdMS_TO_TICKS(2000));
    read_responses(500);

    printf("\nConfiguring address, frequency and parameters...\n");

    send_command("AT+ADDRESS=1");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_responses(200);

    send_command("AT+BAND=865000000");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_responses(200);

    send_command("AT+PARAMETER=9,7,1,12");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_responses(200);

    printf("\nVerifying module settings...\n");

    send_command("AT+OPMODE=?");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_responses(200);

    send_command("AT+ADDRESS=?");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_responses(200);

    send_command("AT+BAND=?");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_responses(200);

    send_command("AT+PARAMETER=?");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_responses(200);
}

void app_main(void)
{
    const char letters[] = "ABCD";

    rylr_init();

    printf("\n====================================\n");
    printf("          RYLR993 TX TEST\n");
    printf("====================================\n");
    printf("TX address: %d\n", MY_ADDRESS);
    printf("RX address: %d\n", RX_ADDRESS);
    printf("UART: 9600 baud, GPIO17 TX, GPIO16 RX\n");

    vTaskDelay(pdMS_TO_TICKS(1000));
    configure_rylr();

    printf("\nStarting in 3 seconds...\n");
    vTaskDelay(pdMS_TO_TICKS(3000));

    for (int seq = 1; seq <= TOTAL_PACKETS; seq++) {
        char payload[64];
        char cmd[128];
        char letter = letters[(seq - 1) % 4];

        snprintf(payload, sizeof(payload),
                 "SEQ=%06d|CHAR=%c", seq, letter);

        snprintf(cmd, sizeof(cmd),
                 "AT+SEND=%d,%d,%s",
                 RX_ADDRESS, (int)strlen(payload), payload);

        printf("TX DATA | SEQ=%06d | CHAR=%c\n",
               seq, letter);

        send_command(cmd);

        // Drain the module's UART response.
        read_responses(200);

        vTaskDelay(pdMS_TO_TICKS(INTERVAL_MS));
    }

    printf("\nSending end-of-test marker...\n");
    send_command("AT+SEND=2,7,END=100");
    read_responses(500);

    printf("\nTX FINISHED: %d data packets attempted\n",
           TOTAL_PACKETS);

    while (1) {
        read_responses(500);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
