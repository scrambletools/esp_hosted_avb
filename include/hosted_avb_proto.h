/*
 * Copyright 2026 Scramble Tools
 * License: MIT
 *
 * esp_hosted_avb wire format. See README.md for rationale and the
 * end-to-end host ↔ coprocessor flow.
 */

#pragma once

#include <stdint.h>

/* Msg-ID base "PTP\0" (0x50545000); low byte is the opcode. The base
 * dates from the component's earlier name, esp_ptp_rpc, and stays so
 * hosts and coprocessors built under either name understand each other.
 * 0xFFFFFFFF is reserved by peer_data_transfer as "invalid". */
#define HOSTED_AVB_MSG_BASE                0x50545000U
#define HOSTED_AVB_MSG_SET_VENDOR_IE_REQ   (HOSTED_AVB_MSG_BASE | 0x01U)
#define HOSTED_AVB_MSG_SET_VENDOR_IE_ACK   (HOSTED_AVB_MSG_BASE | 0x02U)
#define HOSTED_AVB_MSG_ASSOCIATIONS_REQ    (HOSTED_AVB_MSG_BASE | 0x03U)
#define HOSTED_AVB_MSG_ASSOCIATIONS        (HOSTED_AVB_MSG_BASE | 0x04U)
#define HOSTED_AVB_MSG_CONFIG_11B_RATE_REQ (HOSTED_AVB_MSG_BASE | 0x05U)
#define HOSTED_AVB_MSG_CONFIG_11B_RATE_ACK (HOSTED_AVB_MSG_BASE | 0x06U)
#define HOSTED_AVB_MSG_CLOCK_LINK_ARM      (HOSTED_AVB_MSG_BASE | 0x07U)
#define HOSTED_AVB_MSG_CLOCK_LINK_ARM_ACK  (HOSTED_AVB_MSG_BASE | 0x08U)
#define HOSTED_AVB_MSG_CLOCK_LINK_EDGE     (HOSTED_AVB_MSG_BASE | 0x09U)
#define HOSTED_AVB_MSG_WIFI_TIME           (HOSTED_AVB_MSG_BASE | 0x0AU)
/* ESP-AVB-Bridge's ftm_time_responder defines these four payloads. */
#define HOSTED_AVB_MSG_FTM_TRANSFER        (HOSTED_AVB_MSG_BASE | 0x0BU)
#define HOSTED_AVB_MSG_FTM_ASSOCIATIONS    (HOSTED_AVB_MSG_BASE | 0x0CU)
#define HOSTED_AVB_MSG_FTM_RESPONDER_STATUS (HOSTED_AVB_MSG_BASE | 0x0DU)
#define HOSTED_AVB_MSG_BEACON_TIME_STATUS  (HOSTED_AVB_MSG_BASE | 0x0EU)
#define HOSTED_AVB_MSG_WIFI_TIME_CADENCE   (HOSTED_AVB_MSG_BASE | 0x0FU)

/* Vendor IE constants shared between host marshaller, coprocessor
 * handler, and STA parser.
 *
 * Beacon time element (AVB Wireless §2.4.1): OUI 8C:1F:64, type 0x36,
 * sub-ID octets C0 06 (the MA-S 8C-1F-64-36-C plus sub-ID 0x006), then
 * the 76-byte §12.7 Follow_Up, the AP TSF (uint64_t LE µs) and an
 * optional capture bracket (uint16_t LE µs). Its earlier form, type
 * 0x00 under the bare 8C:1F:64 with no sub-ID, is retired: an MA-S
 * holder may not truncate its block to the 24-bit prefix. */
#define PTP_VND_IE_OUI0          0x8C
#define PTP_VND_IE_OUI1          0x1F
#define PTP_VND_IE_OUI2          0x64
#define PTP_VND_IE_OUI_TYPE_AVB_WIRELESS 0x36
#define PTP_VND_IE_SUBID0                0xC0
#define PTP_VND_IE_SUBID1_BEACON_TIME    0x06
#define PTP_VND_IE_SUBID_LEN             2
#define PTP_VND_IE_FOLLOW_UP_LEN            76
#define PTP_VND_IE_TSF_MAPPING_PAYLOAD_LEN  8   /* uint64_t LE µs */
#define PTP_VND_IE_CAPTURE_BRACKET_LEN      2   /* uint16_t LE µs */
#define PTP_VND_IE_CAPTURE_BRACKET_UNKNOWN  0xFFFF

/* SET_VENDOR_IE_REQ wire layout: this 4-byte header followed by a
 * full vendor_ie_data_t buffer (element_id + length + OUI + oui_type
 * + payload), byte-identical to esp_wifi_set_vendor_ie()'s arg.
 * Reserved byte keeps the trailing IE buffer 4-byte aligned. */
typedef struct __attribute__((packed)) {
  uint8_t enable;   /* 0=remove, 1=install/update */
  uint8_t type;     /* wifi_vendor_ie_type_t */
  uint8_t idx;      /* wifi_vendor_ie_id_t */
  uint8_t reserved;
} hosted_avb_set_vendor_ie_t;

/* SET_VENDOR_IE_ACK wire layout. peer_data_transfer confirms only
 * transport delivery, so the call-level esp_err_t comes back here. */
typedef struct __attribute__((packed)) {
  int32_t esp_err;
} hosted_avb_set_vendor_ie_ack_t;

/* CONFIG_11B_RATE_REQ wire layout: esp_wifi_config_11b_rate() on the
 * coprocessor, which esp-hosted does not forward. With 802.11b off the
 * AP sends beacons, management and group addressed frames at 6 Mbps
 * OFDM instead of 1 Mbps DSSS. The radio accepts it only between
 * esp_wifi_init() and esp_wifi_start(), so the host waits for the ACK
 * before it starts Wi-Fi. */
typedef struct __attribute__((packed)) {
  uint8_t ifx;      /* wifi_interface_t */
  uint8_t disable;  /* 1 = 802.11b rates off */
  uint8_t reserved[2];
} hosted_avb_config_11b_rate_t;

/* CONFIG_11B_RATE_ACK wire layout: the call's esp_err_t. */
typedef struct __attribute__((packed)) {
  int32_t esp_err;
} hosted_avb_config_11b_rate_ack_t;

/* ASSOCIATIONS wire layout: the stations associated with the
 * coprocessor's access point, sent after each join, leave and AP stop
 * has been forwarded to the host, and in answer to ASSOCIATIONS_REQ
 * (which carries only the version byte). The host reconciles its gPTP
 * peers to it, so it serves only the stations the radio has. radio_boot
 * is random per coprocessor boot and generation advances with every
 * change; neither is ever 0. LIFECYCLE is set once the coprocessor's
 * esp-hosted reports association changes (the association lifecycle
 * patch); until then the list cannot be trusted and the host goes by
 * its own events. */
#define HOSTED_AVB_ASSOCIATIONS_VERSION        1
#define HOSTED_AVB_ASSOCIATIONS_MAX            16
#define HOSTED_AVB_ASSOCIATIONS_FLAG_LIFECYCLE 0x01

typedef struct __attribute__((packed)) {
  uint8_t version;
  uint8_t flags;
  uint8_t count;
  uint8_t reserved;
  uint32_t radio_boot;
  uint32_t generation;
  uint8_t macs[HOSTED_AVB_ASSOCIATIONS_MAX][6];
} hosted_avb_associations_t;

/* Version 2 appends a flags byte per station, in macs[] order. The
 * coprocessor sends it only to a host whose ASSOCIATIONS_REQ carried
 * version 2 or later, so a host that asks for version 1 keeps the
 * layout it checks by size. A host takes a longer report of version 2
 * or later and reads the part it knows. LISTED says the radio's station
 * list had the station when the report was made, so its other bits were
 * read; without it, as from an IDF whose wifi_sta_info_t has no FTM
 * Initiator bit, nothing is known about the station. FTM_INITIATOR is
 * the FTM Initiator bit of the station's Extended Capabilities. */
#define HOSTED_AVB_ASSOCIATIONS_VERSION_STATIONS 2
#define HOSTED_AVB_STATION_FTM_INITIATOR         0x01
#define HOSTED_AVB_STATION_LISTED                0x80

typedef struct __attribute__((packed)) {
  hosted_avb_associations_t report;
  uint8_t station_flags[HOSTED_AVB_ASSOCIATIONS_MAX];
} hosted_avb_associations_v2_t;

/* Clock link (CONFIG_HOSTED_AVB_CLOCK_LINK): the host arms the
 * coprocessor for edge `sequence` (ARM), the coprocessor answers whether
 * it armed (ARM_ACK), the host pulses the link, and the coprocessor sends
 * what its timer latched (EDGE). */
#define HOSTED_AVB_CLOCK_LINK_VERSION 1

typedef struct __attribute__((packed)) {
  uint8_t version;
  uint8_t accepted; /* ARM_ACK: 1 when armed for this edge */
  uint8_t reserved[2];
  uint32_t host_boot;
  uint32_t sequence;
  uint32_t coprocessor_boot; /* ARM_ACK */
} hosted_avb_clock_link_arm_t;

typedef struct __attribute__((packed)) {
  uint8_t version;
  uint8_t valid;
  uint8_t reserved[2];
  uint32_t host_boot;
  uint32_t sequence;
  uint32_t coprocessor_boot;
  uint64_t edge_ticks;       /* coprocessor 40 MHz timer at the edge */
  uint64_t mac_before_ticks; /* the timer around the MAC clock read */
  uint64_t mac_after_ticks;
  uint32_t mac_us;           /* coprocessor Wi-Fi MAC clock, us */
  uint32_t reserved2;
} hosted_avb_clock_link_edge_t;

_Static_assert(sizeof(hosted_avb_clock_link_arm_t) == 16, "clock link arm");
_Static_assert(sizeof(hosted_avb_clock_link_edge_t) == 48, "clock link edge");

/* Wi-Fi time (coprocessor to host): one per FTM session of a coprocessor
 * station's time engine. An OBSERVED one pairs the coprocessor's
 * clock-link timer (cp_ns) with gPTP time at the same instant, taken from
 * the responder's Follow_Up and the measured round trip. */
#define HOSTED_AVB_WIFI_TIME_VERSION 1

typedef enum {
  HOSTED_AVB_WIFI_TIME_OBSERVED = 0,
  HOSTED_AVB_WIFI_TIME_NO_REPORT,    /* the session ended with no report */
  HOSTED_AVB_WIFI_TIME_FAILED,       /* a report with a failure status */
  HOSTED_AVB_WIFI_TIME_NO_FOLLOW_UP, /* under two measurements had one */
  HOSTED_AVB_WIFI_TIME_REJECTED,     /* failed a rate, span or RTT check */
  HOSTED_AVB_WIFI_TIME_NO_MAP,       /* the MAC clock could not be mapped */
  HOSTED_AVB_WIFI_TIME_NOT_STARTED,  /* the session could not start */
  HOSTED_AVB_WIFI_TIME_RESULTS
} hosted_avb_wifi_time_result_t;

/* Where the responder's clock rate against ours came from: the burst's
 * own measurements, or with only one, the previous session's, or the
 * last rate seen. */
typedef enum {
  HOSTED_AVB_WIFI_TIME_RATE_BURST = 0,
  HOSTED_AVB_WIFI_TIME_RATE_SESSIONS,
  HOSTED_AVB_WIFI_TIME_RATE_HELD,
} hosted_avb_wifi_time_rate_t;

typedef struct __attribute__((packed)) {
  uint8_t version;
  uint8_t result; /* hosted_avb_wifi_time_result_t */
  uint8_t ftm_status;
  uint8_t entries;
  uint8_t follow_ups; /* entries that carried a Follow_Up */
  uint8_t granted_frames;
  uint8_t domain;
  int8_t log_interval;
  uint32_t coprocessor_boot;
  uint32_t session;
  int64_t cp_ns;        /* clock-link timer at the measurement, ns */
  int64_t reference_ns; /* gPTP time at that instant */
  int32_t rtt_ps;
  int32_t rate_ppb; /* the responder's gPTP rate against the timer */
  uint32_t map_uncertainty_ns;
  int32_t map_shift_ns; /* MAC clock map change across the session */
  uint16_t time_base;
  uint8_t source_port[10];
  int8_t rssi;
  uint8_t refused;     /* Follow_Ups the responder sent empty (declined) */
  uint8_t rate_source; /* hosted_avb_wifi_time_rate_t */
  uint8_t reserved;
} hosted_avb_wifi_time_t;

_Static_assert(sizeof(hosted_avb_wifi_time_t) == 64, "wifi time");

/* Wi-Fi time cadence (host to coprocessor): how often a coprocessor
 * station's time engine starts an FTM session. A host whose wired link is
 * the time source asks for a slow standby cadence, which frees the access
 * point's responder for stations that depend on it, and for the engine's
 * default again when wired time is lost or it fails over. A coprocessor
 * without the handler ignores it and keeps its default. */
#define HOSTED_AVB_WIFI_TIME_CADENCE_VERSION 1

typedef struct __attribute__((packed)) {
  uint8_t version;
  uint8_t reserved;
  uint16_t cadence_ms; /* 0: the engine's default (125 ms) */
} hosted_avb_wifi_time_cadence_t;

_Static_assert(sizeof(hosted_avb_wifi_time_cadence_t) == 4, "wifi cadence");
