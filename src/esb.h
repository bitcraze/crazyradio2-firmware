/**
 * ,---------,       ____  _ __
 * |  ,-^-,  |      / __ )(_) /_______________ _____  ___
 * | (  O  ) |     / __  / / __/ ___/ ___/ __ `/_  / / _ \
 * | / ,--´  |    / /_/ / / /_/ /__/ /  / /_/ / / /_/  __/
 *    +------`   /_____/_/\__/\___/_/   \__,_/ /___/\___/
 *
 * Copyright 2023 Bitcraze AB
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
 * documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
 * WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
 * COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define ESB_MAX_PAYLOAD_LENGTH 63

// Highest usable radio channel (2400MHz + ESB_MAX_CHANNEL). Higher channels are
// accepted but no packet is sent, so communication appears to be lost.
#if defined(CONFIG_RADIO_CHANNEL_LIMIT)
#define ESB_MAX_CHANNEL 80
#else
#define ESB_MAX_CHANNEL 100
#endif

typedef enum {
    esbTestModeIdle = 0,
    esbTestModeUnmodulatedCarrier = 1,
    esbTestModeModulatedCarrier1M = 2,
    esbTestModeModulatedCarrier2M = 3,
} esbTestMode_t;

struct esbTestState_s {
    uint8_t mode;
    uint8_t channel;
    uint8_t nrf_tx_power;
    uint8_t pa_power;
} __attribute__((packed));

bool esb_is_valid_nrf_tx_power(uint8_t raw_power);
bool esb_test_mode_is_active(void);
bool esb_set_test_mode(esbTestMode_t mode);
bool esb_set_test_nrf_tx_power(uint8_t raw_power);
bool esb_set_test_pa_power(uint8_t power);
void esb_get_test_state(struct esbTestState_s *test_state);

void esb_init();
void esb_deinit();

/**
 * @brief Set the radio channel to be used for the next communications
 * 
 * The radio frequency will be 2400MHz + \p channel
 * 
 * @param channel A channel from 0 to ESB_MAX_CHANNEL. Higher channels are ignored.
 */
void esb_set_channel(uint16_t channel);

/**
 * @brief Possible radio bitrate
 */
typedef enum {
    radioBitrate1M,
    radioBitrate2M
} esbBitrate_t;

/**
 * @brief Set the number of retries if no ack has been received
 * @param value Number of retries
 * 
 * @note This also affects no-ack (ie. broadcast) packets: no-ack packet will always be sent "arc" times in a row
 */
void esb_set_arc(int value);

/**
 * @brief Set if an ack will be received or not
 * @param enabled True to receive an ack after sending a packet. False to just send.
 * 
 * Setting ack_enabled to false is usually done to send broadcast packets
 */
void esb_set_ack_enabled(bool enabled);

/**
 * @brief Set the radio bitrate for the next communications
 * @param bitrate The bitrate to set
 */
void esb_set_bitrate(esbBitrate_t bitrate);

/**
 * @brief Set the radio address
 * @param address Radio address
 */
void esb_set_address(uint8_t address[5]);

/**
 * @brief ESB radio packet
 * 
 * This structure is a packed structure that contains all data that can be read and written
 * by the nRF radio hardware. The field \a s1 will be filled up by the esb_send_packet() function.
 */
struct esbPacket_s {
    uint8_t length;
    uint8_t s1;
    char data[ESB_MAX_PAYLOAD_LENGTH];
} __attribute__((packed));

/**
 * Send a packet and wait for and receive an acknowledgement
 * 
 * @param packet ESB packet to send
 * @param ack Structure that will be filled up with the ESB ack packet
 * @param rssi Pointer to a u8 that will be filled up with the ACK RSSI
 * @param retry Number of retries required to receive an ack
 * 
 * @return true if an ack has been properly received, false otherwise. the parameters
 *         ack and rssi are only filled up if an ack has been received.
 * 
 * @note This function will always return false if ack_enabled has been set to false.
*/
bool esb_send_packet(struct esbPacket_s *packet, struct esbPacket_s * ack, uint8_t *rssi, uint8_t *retry);

/**
 * @brief Enable or disable continuous carrier mode
 * 
 * When continuous carrier mode is enabled, the radio will transmit a continuous
 * unmodulated carrier wave on the set channel. This is useful for testing
 * purposes, such as measuring output power or spectrum analysis.
 * 
 * @param enable true to enable continuous carrier mode, false to disable it
 * @return true if the operation was successful, false otherwise
 */
bool esb_set_continuous_carrier(bool enable);

/**
 * @brief Set packet loss simulation parameters
 * 
 * This function allows to simulate packet loss for testing purposes.
 * 
 * @param packet_loss_percent Percentage of packets to drop (0-100)
 * @param ack_loss_percent Percentage of acks to drop (0-100)
 */
void esb_set_packet_loss_simulation(uint8_t packet_loss_percent, uint8_t ack_loss_percent);

/**
 * @brief Sniffer received packet structure
 */
struct esbSnifferPacket_s {
    uint8_t length;
    uint8_t rssi;
    uint8_t pipe;
    uint32_t timestamp_us;
    uint8_t data[ESB_MAX_PAYLOAD_LENGTH];
};

/**
 * @brief Callback type for sniffer received packets (called from ISR context)
 */
typedef void (*esb_sniffer_rx_cb_t)(const struct esbSnifferPacket_s *packet);

/**
 * @brief Start sniffer mode (continuous RX on pipes 0 and 1)
 * @param cb Callback invoked from ISR for each received packet
 */
void esb_sniffer_start(esb_sniffer_rx_cb_t cb);

/**
 * @brief Stop sniffer mode and return radio to idle
 */
void esb_sniffer_stop(void);

/**
 * @brief Send a no-ack broadcast packet while in sniffer mode
 *
 * Temporarily stops continuous RX, sets the TX address, transmits the packet,
 * then restores the original pipe 0 address and resumes RX.
 *
 * @param packet ESB packet to send (length and data fields must be set)
 * @param address 5-byte TX address to send the packet to
 * @return true if the packet was sent successfully, false otherwise
 */
bool esb_sniffer_send(struct esbPacket_s *packet, uint8_t address[5]);

/**
 * @brief Check if sniffer mode is currently active
 * @return true if sniffer is active
 */
bool esb_sniffer_is_active(void);

/**
 * @brief Set the address for pipe 1 (used by sniffer mode)
 * @param address 5-byte address
 */
void esb_set_address_pipe1(uint8_t address[5]);
