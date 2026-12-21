
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_err.h"

#define RYLR_UART       UART_NUM_2
#define RYLR_TX_PIN     17
#define RYLR_RX_PIN     16
#define RYLR_BAUD       9600

#define MY_ADDRESS      2
#define TX_ADDRESS      1

#define TOTAL_PACKETS   100
#define AVG_WINDOW      10
#define LINE_SIZE       512

static bool seen[TOTAL_PACKETS + 1] = {false};

static int packets_received = 0;
static int packets_lost = 0;
static int duplicates = 0;
static int integrity_pass = 0;
static int integrity_fail = 0;
static int invalid_packets = 0;
static int highest_sequence = 0;
static bool final_received = false;

static long rssi_total = 0;
static long snr_total = 0;

static int rssi_window[AVG_WINDOW];
static int snr_window[AVG_WINDOW];
static int window_count = 0;
static int window_index = 0;

static const char letters[] = "ABCD";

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

static void read_setup_response(int wait_ms)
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
    read_setup_response(300);

    printf("Sending reset command ATZ...\n");
    send_command("ATZ");
    vTaskDelay(pdMS_TO_TICKS(2000));
    read_setup_response(500);

    printf("\nConfiguring receiver...\n");

    send_command("AT+ADDRESS=2");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_setup_response(200);

    send_command("AT+BAND=865000000");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_setup_response(200);

    send_command("AT+PARAMETER=9,7,1,12");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_setup_response(200);

    printf("\nVerifying module settings...\n");

    send_command("AT+OPMODE=?");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_setup_response(200);

    send_command("AT+ADDRESS=?");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_setup_response(200);

    send_command("AT+BAND=?");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_setup_response(200);

    send_command("AT+PARAMETER=?");
    vTaskDelay(pdMS_TO_TICKS(300));
    read_setup_response(200);
}

static void update_signal_average(int rssi, int snr)
{
    rssi_total += rssi;
    snr_total += snr;

    rssi_window[window_index] = rssi;
    snr_window[window_index] = snr;

    window_index = (window_index + 1) % AVG_WINDOW;

    if (window_count < AVG_WINDOW) {
        window_count++;
    }
}

static float average_window(const int values[])
{
    if (window_count == 0) {
        return 0.0f;
    }

    long sum = 0;

    for (int i = 0; i < window_count; i++) {
        sum += values[i];
    }

    return (float)sum / window_count;
}

static void print_statistics(bool final_report)
{
    int limit = final_report ? TOTAL_PACKETS : highest_sequence;
    int received_in_range = 0;

    for (int i = 1; i <= limit; i++) {
        if (seen[i]) {
            received_in_range++;
        }
    }

    int expected = limit;
    packets_lost = expected - received_in_range;

    float received_pct = expected > 0
        ? 100.0f * received_in_range / expected : 0.0f;

    float lost_pct = expected > 0
        ? 100.0f * packets_lost / expected : 0.0f;

    printf("\n====================================\n");
    printf(final_report
           ? "          FINAL STATISTICS\n"
           : "           LIVE STATISTICS\n");
    printf("====================================\n");

    printf("Packets received : %d\n", packets_received);
    printf("Packets lost     : %d\n", packets_lost);
    printf("Total received %% : %.2f%%\n", received_pct);
    printf("Total lost %%     : %.2f%%\n", lost_pct);
    printf("Duplicates        : %d\n", duplicates);
    printf("Integrity PASS    : %d\n", integrity_pass);
    printf("Integrity FAIL    : %d\n", integrity_fail);
    printf("Invalid packets   : %d\n", invalid_packets);

    if (packets_received > 0) {
        printf("Average RSSI      : %.2f dBm\n",
               (float)rssi_total / packets_received);
        printf("Average SNR       : %.2f dB\n",
               (float)snr_total / packets_received);
        printf("Last %d RSSI avg   : %.2f dBm\n",
               window_count, average_window(rssi_window));
        printf("Last %d SNR avg    : %.2f dB\n",
               window_count, average_window(snr_window));
    } else {
        printf("Average RSSI      : N/A\n");
        printf("Average SNR       : N/A\n");
    }

    printf("====================================\n");
}

static void process_packet(char *line)
{
    // Ignore AT command responses, OK, startup messages, etc.
    if (strncmp(line, "+RCV=", 5) != 0) {
        return;
    }

    int sender, length, rssi, snr;
    char payload[256];

    // Test payloads do not contain commas.
    if (sscanf(line, "+RCV=%d,%d,%255[^,],%d,%d",
               &sender, &length, payload, &rssi, &snr) != 5) {
        invalid_packets++;
        printf("INVALID RYLR RESPONSE: %s\n", line);
        return;
    }

    if (sender != TX_ADDRESS) {
        printf("Ignored sender address %d\n", sender);
        return;
    }

    if (strcmp(payload, "END=100") == 0) {
        final_received = true;
        print_statistics(true);
        printf("End marker received. Test complete.\n");
        return;
    }

    int sequence;
    char received_letter;

    if (sscanf(payload, "SEQ=%d|CHAR=%c",
               &sequence, &received_letter) != 2) {
        invalid_packets++;
        printf("INVALID PAYLOAD: %s\n", payload);
        return;
    }

    if (sequence < 1 || sequence > TOTAL_PACKETS) {
        invalid_packets++;
        printf("OUT-OF-RANGE SEQUENCE: %d\n", sequence);
        return;
    }

    printf("\nRX DATA | SEQ=%06d | CHAR=%c\n",
           sequence, received_letter);
    printf("RSSI=%d dBm | SNR=%d dB\n", rssi, snr);

    char expected_letter = letters[(sequence - 1) % 4];

    if (received_letter == expected_letter) {
        integrity_pass++;
        printf("INTEGRITY: PASS (expected %c)\n", expected_letter);
    } else {
        integrity_fail++;
        printf("INTEGRITY: FAIL (expected %c, got %c)\n",
               expected_letter, received_letter);
    }

    if (seen[sequence]) {
        duplicates++;
        printf("DUPLICATE sequence: %d\n", sequence);
        return;
    }

    seen[sequence] = true;
    packets_received++;

    if (sequence > highest_sequence) {
        highest_sequence = sequence;
    }

    update_signal_average(rssi, snr);
    print_statistics(false);
}

void app_main(void)
{
    uint8_t buf[256];
    char line[LINE_SIZE];
    int line_index = 0;

    rylr_init();

    printf("\n====================================\n");
    printf("          RYLR993 RX TEST\n");
    printf("====================================\n");
    printf("RX address: %d\n", MY_ADDRESS);
    printf("Expected TX address: %d\n", TX_ADDRESS);
    printf("Frequency: 865 MHz\n");
    printf("UART: 9600 baud\n");

    vTaskDelay(pdMS_TO_TICKS(1000));
    configure_rylr();

    printf("\n====================================\n");
    printf("          RECEIVER READY\n");
    printf("====================================\n");
    printf("SF9 | BW125 kHz | CR4/5 | Preamble 12\n");
    printf("Waiting for +RCV messages...\n\n");

    while (1) {
        int n = uart_read_bytes(
            RYLR_UART, buf, sizeof(buf), pdMS_TO_TICKS(100));

        if (n <= 0) {
            continue;
        }

        for (int i = 0; i < n; i++) {
            char c = (char)buf[i];

            if (c == '\r' || c == '\n') {
                if (line_index > 0) {
                    line[line_index] = '\0';
                    process_packet(line);
                    line_index = 0;
                }
            } else if (line_index < LINE_SIZE - 1) {
                line[line_index++] = c;
            } else {
                line_index = 0;
                invalid_packets++;
                printf("UART line too long; discarded\n");
            }
        }

        if (final_received) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}
