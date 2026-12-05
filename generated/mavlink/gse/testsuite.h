/** @file
 *    @brief MAVLink comm protocol testsuite generated from gse.xml
 *    @see https://mavlink.io/en/
 */
#pragma once
#ifndef GSE_TESTSUITE_H
#define GSE_TESTSUITE_H

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MAVLINK_TEST_ALL
#define MAVLINK_TEST_ALL
static void mavlink_test_common(uint8_t, uint8_t, mavlink_message_t *last_msg);
static void mavlink_test_gse(uint8_t, uint8_t, mavlink_message_t *last_msg);

static void mavlink_test_all(uint8_t system_id, uint8_t component_id, mavlink_message_t *last_msg)
{
    mavlink_test_common(system_id, component_id, last_msg);
    mavlink_test_gse(system_id, component_id, last_msg);
}
#endif

#include "../common/testsuite.h"


static void mavlink_test_gse_status(uint8_t system_id, uint8_t component_id, mavlink_message_t *last_msg)
{
#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
    mavlink_status_t *status = mavlink_get_channel_status(MAVLINK_COMM_0);
        if ((status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) && MAVLINK_MSG_ID_GSE_STATUS >= 256) {
            return;
        }
#endif
    mavlink_message_t msg;
        uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
        uint16_t i;
    mavlink_gse_status_t packet_in = {
        963497464,45.0,29
    };
    mavlink_gse_status_t packet1, packet2;
        memset(&packet1, 0, sizeof(packet1));
        packet1.time_boot_ms = packet_in.time_boot_ms;
        packet1.pressure_psi = packet_in.pressure_psi;
        packet1.system_state = packet_in.system_state;


#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
        if (status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) {
           // cope with extensions
           memset(MAVLINK_MSG_ID_GSE_STATUS_MIN_LEN + (char *)&packet1, 0, sizeof(packet1)-MAVLINK_MSG_ID_GSE_STATUS_MIN_LEN);
        }
#endif
        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_status_encode(system_id, component_id, &msg, &packet1);
    mavlink_msg_gse_status_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_status_pack(system_id, component_id, &msg , packet1.time_boot_ms , packet1.pressure_psi , packet1.system_state );
    mavlink_msg_gse_status_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_status_pack_chan(system_id, component_id, MAVLINK_COMM_0, &msg , packet1.time_boot_ms , packet1.pressure_psi , packet1.system_state );
    mavlink_msg_gse_status_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
        mavlink_msg_to_send_buffer(buffer, &msg);
        for (i=0; i<mavlink_msg_get_send_buffer_length(&msg); i++) {
            comm_send_ch(MAVLINK_COMM_0, buffer[i]);
        }
    mavlink_msg_gse_status_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_status_send(MAVLINK_COMM_1 , packet1.time_boot_ms , packet1.pressure_psi , packet1.system_state );
    mavlink_msg_gse_status_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

#ifdef MAVLINK_HAVE_GET_MESSAGE_INFO
    MAVLINK_ASSERT(mavlink_get_message_info_by_name("GSE_STATUS") != NULL);
    MAVLINK_ASSERT(mavlink_get_message_info_by_id(MAVLINK_MSG_ID_GSE_STATUS) != NULL);
#endif
}

static void mavlink_test_daq_sensors(uint8_t system_id, uint8_t component_id, mavlink_message_t *last_msg)
{
#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
    mavlink_status_t *status = mavlink_get_channel_status(MAVLINK_COMM_0);
        if ((status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) && MAVLINK_MSG_ID_DAQ_SENSORS >= 256) {
            return;
        }
#endif
    mavlink_message_t msg;
        uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
        uint16_t i;
    mavlink_daq_sensors_t packet_in = {
        963497464,963497672,963497880,963498088,963498296,{ 963498504, 963498505, 963498506, 963498507 },{ 963499336, 963499337, 963499338, 963499339 },{ 963500168, 963500169, 963500170, 963500171 },{ 963501000, 963501001, 963501002 },{ 21395, 21396, 21397, 21398 },{ 21811, 21812, 21813 },{ 159, 160, 161, 162 },171,238,49,116,183,250,61
    };
    mavlink_daq_sensors_t packet1, packet2;
        memset(&packet1, 0, sizeof(packet1));
        packet1.sequence = packet_in.sequence;
        packet1.time_boot_ms = packet_in.time_boot_ms;
        packet1.temperature_time_ms = packet_in.temperature_time_ms;
        packet1.pressure_time_ms = packet_in.pressure_time_ms;
        packet1.acceleration_time_ms = packet_in.acceleration_time_ms;
        packet1.tc_enabled_mask = packet_in.tc_enabled_mask;
        packet1.tc_valid_mask = packet_in.tc_valid_mask;
        packet1.cj_valid_mask = packet_in.cj_valid_mask;
        packet1.fault_valid_mask = packet_in.fault_valid_mask;
        packet1.pressure_valid_mask = packet_in.pressure_valid_mask;
        packet1.acceleration_flags = packet_in.acceleration_flags;
        packet1.logging = packet_in.logging;

        mav_array_memcpy(packet1.temperature_mc, packet_in.temperature_mc, sizeof(int32_t)*4);
        mav_array_memcpy(packet1.cold_junction_mc, packet_in.cold_junction_mc, sizeof(int32_t)*4);
        mav_array_memcpy(packet1.pressure_ua, packet_in.pressure_ua, sizeof(int32_t)*4);
        mav_array_memcpy(packet1.acceleration_mg, packet_in.acceleration_mg, sizeof(int32_t)*3);
        mav_array_memcpy(packet1.pressure_raw, packet_in.pressure_raw, sizeof(uint16_t)*4);
        mav_array_memcpy(packet1.acceleration_raw, packet_in.acceleration_raw, sizeof(int16_t)*3);
        mav_array_memcpy(packet1.tc_fault, packet_in.tc_fault, sizeof(uint8_t)*4);

#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
        if (status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) {
           // cope with extensions
           memset(MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN + (char *)&packet1, 0, sizeof(packet1)-MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN);
        }
#endif
        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_sensors_encode(system_id, component_id, &msg, &packet1);
    mavlink_msg_daq_sensors_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_sensors_pack(system_id, component_id, &msg , packet1.sequence , packet1.time_boot_ms , packet1.temperature_time_ms , packet1.pressure_time_ms , packet1.acceleration_time_ms , packet1.temperature_mc , packet1.cold_junction_mc , packet1.pressure_ua , packet1.acceleration_mg , packet1.pressure_raw , packet1.acceleration_raw , packet1.tc_fault , packet1.tc_enabled_mask , packet1.tc_valid_mask , packet1.cj_valid_mask , packet1.fault_valid_mask , packet1.pressure_valid_mask , packet1.acceleration_flags , packet1.logging );
    mavlink_msg_daq_sensors_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_sensors_pack_chan(system_id, component_id, MAVLINK_COMM_0, &msg , packet1.sequence , packet1.time_boot_ms , packet1.temperature_time_ms , packet1.pressure_time_ms , packet1.acceleration_time_ms , packet1.temperature_mc , packet1.cold_junction_mc , packet1.pressure_ua , packet1.acceleration_mg , packet1.pressure_raw , packet1.acceleration_raw , packet1.tc_fault , packet1.tc_enabled_mask , packet1.tc_valid_mask , packet1.cj_valid_mask , packet1.fault_valid_mask , packet1.pressure_valid_mask , packet1.acceleration_flags , packet1.logging );
    mavlink_msg_daq_sensors_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
        mavlink_msg_to_send_buffer(buffer, &msg);
        for (i=0; i<mavlink_msg_get_send_buffer_length(&msg); i++) {
            comm_send_ch(MAVLINK_COMM_0, buffer[i]);
        }
    mavlink_msg_daq_sensors_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_sensors_send(MAVLINK_COMM_1 , packet1.sequence , packet1.time_boot_ms , packet1.temperature_time_ms , packet1.pressure_time_ms , packet1.acceleration_time_ms , packet1.temperature_mc , packet1.cold_junction_mc , packet1.pressure_ua , packet1.acceleration_mg , packet1.pressure_raw , packet1.acceleration_raw , packet1.tc_fault , packet1.tc_enabled_mask , packet1.tc_valid_mask , packet1.cj_valid_mask , packet1.fault_valid_mask , packet1.pressure_valid_mask , packet1.acceleration_flags , packet1.logging );
    mavlink_msg_daq_sensors_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

#ifdef MAVLINK_HAVE_GET_MESSAGE_INFO
    MAVLINK_ASSERT(mavlink_get_message_info_by_name("DAQ_SENSORS") != NULL);
    MAVLINK_ASSERT(mavlink_get_message_info_by_id(MAVLINK_MSG_ID_DAQ_SENSORS) != NULL);
#endif
}

static void mavlink_test_daq_control(uint8_t system_id, uint8_t component_id, mavlink_message_t *last_msg)
{
#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
    mavlink_status_t *status = mavlink_get_channel_status(MAVLINK_COMM_0);
        if ((status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) && MAVLINK_MSG_ID_DAQ_CONTROL >= 256) {
            return;
        }
#endif
    mavlink_message_t msg;
        uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
        uint16_t i;
    mavlink_daq_control_t packet_in = {
        963497464,17,84,151
    };
    mavlink_daq_control_t packet1, packet2;
        memset(&packet1, 0, sizeof(packet1));
        packet1.request_id = packet_in.request_id;
        packet1.target_system = packet_in.target_system;
        packet1.target_component = packet_in.target_component;
        packet1.action = packet_in.action;


#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
        if (status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) {
           // cope with extensions
           memset(MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN + (char *)&packet1, 0, sizeof(packet1)-MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN);
        }
#endif
        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_control_encode(system_id, component_id, &msg, &packet1);
    mavlink_msg_daq_control_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_control_pack(system_id, component_id, &msg , packet1.request_id , packet1.target_system , packet1.target_component , packet1.action );
    mavlink_msg_daq_control_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_control_pack_chan(system_id, component_id, MAVLINK_COMM_0, &msg , packet1.request_id , packet1.target_system , packet1.target_component , packet1.action );
    mavlink_msg_daq_control_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
        mavlink_msg_to_send_buffer(buffer, &msg);
        for (i=0; i<mavlink_msg_get_send_buffer_length(&msg); i++) {
            comm_send_ch(MAVLINK_COMM_0, buffer[i]);
        }
    mavlink_msg_daq_control_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_control_send(MAVLINK_COMM_1 , packet1.request_id , packet1.target_system , packet1.target_component , packet1.action );
    mavlink_msg_daq_control_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

#ifdef MAVLINK_HAVE_GET_MESSAGE_INFO
    MAVLINK_ASSERT(mavlink_get_message_info_by_name("DAQ_CONTROL") != NULL);
    MAVLINK_ASSERT(mavlink_get_message_info_by_id(MAVLINK_MSG_ID_DAQ_CONTROL) != NULL);
#endif
}

static void mavlink_test_daq_control_ack(uint8_t system_id, uint8_t component_id, mavlink_message_t *last_msg)
{
#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
    mavlink_status_t *status = mavlink_get_channel_status(MAVLINK_COMM_0);
        if ((status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) && MAVLINK_MSG_ID_DAQ_CONTROL_ACK >= 256) {
            return;
        }
#endif
    mavlink_message_t msg;
        uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
        uint16_t i;
    mavlink_daq_control_ack_t packet_in = {
        963497464,17,84,151,218,29
    };
    mavlink_daq_control_ack_t packet1, packet2;
        memset(&packet1, 0, sizeof(packet1));
        packet1.request_id = packet_in.request_id;
        packet1.target_system = packet_in.target_system;
        packet1.target_component = packet_in.target_component;
        packet1.action = packet_in.action;
        packet1.stage = packet_in.stage;
        packet1.result = packet_in.result;


#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
        if (status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) {
           // cope with extensions
           memset(MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN + (char *)&packet1, 0, sizeof(packet1)-MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN);
        }
#endif
        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_control_ack_encode(system_id, component_id, &msg, &packet1);
    mavlink_msg_daq_control_ack_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_control_ack_pack(system_id, component_id, &msg , packet1.request_id , packet1.target_system , packet1.target_component , packet1.action , packet1.stage , packet1.result );
    mavlink_msg_daq_control_ack_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_control_ack_pack_chan(system_id, component_id, MAVLINK_COMM_0, &msg , packet1.request_id , packet1.target_system , packet1.target_component , packet1.action , packet1.stage , packet1.result );
    mavlink_msg_daq_control_ack_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
        mavlink_msg_to_send_buffer(buffer, &msg);
        for (i=0; i<mavlink_msg_get_send_buffer_length(&msg); i++) {
            comm_send_ch(MAVLINK_COMM_0, buffer[i]);
        }
    mavlink_msg_daq_control_ack_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_control_ack_send(MAVLINK_COMM_1 , packet1.request_id , packet1.target_system , packet1.target_component , packet1.action , packet1.stage , packet1.result );
    mavlink_msg_daq_control_ack_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

#ifdef MAVLINK_HAVE_GET_MESSAGE_INFO
    MAVLINK_ASSERT(mavlink_get_message_info_by_name("DAQ_CONTROL_ACK") != NULL);
    MAVLINK_ASSERT(mavlink_get_message_info_by_id(MAVLINK_MSG_ID_DAQ_CONTROL_ACK) != NULL);
#endif
}

static void mavlink_test_gse_relay_control(uint8_t system_id, uint8_t component_id, mavlink_message_t *last_msg)
{
#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
    mavlink_status_t *status = mavlink_get_channel_status(MAVLINK_COMM_0);
        if ((status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) && MAVLINK_MSG_ID_GSE_RELAY_CONTROL >= 256) {
            return;
        }
#endif
    mavlink_message_t msg;
        uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
        uint16_t i;
    mavlink_gse_relay_control_t packet_in = {
        963497464,963497672,29,96
    };
    mavlink_gse_relay_control_t packet1, packet2;
        memset(&packet1, 0, sizeof(packet1));
        packet1.token = packet_in.token;
        packet1.duration_ms = packet_in.duration_ms;
        packet1.target_system = packet_in.target_system;
        packet1.target_component = packet_in.target_component;


#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
        if (status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) {
           // cope with extensions
           memset(MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN + (char *)&packet1, 0, sizeof(packet1)-MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN);
        }
#endif
        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_relay_control_encode(system_id, component_id, &msg, &packet1);
    mavlink_msg_gse_relay_control_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_relay_control_pack(system_id, component_id, &msg , packet1.token , packet1.duration_ms , packet1.target_system , packet1.target_component );
    mavlink_msg_gse_relay_control_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_relay_control_pack_chan(system_id, component_id, MAVLINK_COMM_0, &msg , packet1.token , packet1.duration_ms , packet1.target_system , packet1.target_component );
    mavlink_msg_gse_relay_control_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
        mavlink_msg_to_send_buffer(buffer, &msg);
        for (i=0; i<mavlink_msg_get_send_buffer_length(&msg); i++) {
            comm_send_ch(MAVLINK_COMM_0, buffer[i]);
        }
    mavlink_msg_gse_relay_control_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_relay_control_send(MAVLINK_COMM_1 , packet1.token , packet1.duration_ms , packet1.target_system , packet1.target_component );
    mavlink_msg_gse_relay_control_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

#ifdef MAVLINK_HAVE_GET_MESSAGE_INFO
    MAVLINK_ASSERT(mavlink_get_message_info_by_name("GSE_RELAY_CONTROL") != NULL);
    MAVLINK_ASSERT(mavlink_get_message_info_by_id(MAVLINK_MSG_ID_GSE_RELAY_CONTROL) != NULL);
#endif
}

static void mavlink_test_gse_relay_status(uint8_t system_id, uint8_t component_id, mavlink_message_t *last_msg)
{
#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
    mavlink_status_t *status = mavlink_get_channel_status(MAVLINK_COMM_0);
        if ((status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) && MAVLINK_MSG_ID_GSE_RELAY_STATUS >= 256) {
            return;
        }
#endif
    mavlink_message_t msg;
        uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
        uint16_t i;
    mavlink_gse_relay_status_t packet_in = {
        963497464,963497672,963497880,41,108,175,242
    };
    mavlink_gse_relay_status_t packet1, packet2;
        memset(&packet1, 0, sizeof(packet1));
        packet1.next_token = packet_in.next_token;
        packet1.request_token = packet_in.request_token;
        packet1.remaining_ms = packet_in.remaining_ms;
        packet1.target_system = packet_in.target_system;
        packet1.target_component = packet_in.target_component;
        packet1.state = packet_in.state;
        packet1.result = packet_in.result;


#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
        if (status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) {
           // cope with extensions
           memset(MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN + (char *)&packet1, 0, sizeof(packet1)-MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN);
        }
#endif
        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_relay_status_encode(system_id, component_id, &msg, &packet1);
    mavlink_msg_gse_relay_status_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_relay_status_pack(system_id, component_id, &msg , packet1.next_token , packet1.request_token , packet1.remaining_ms , packet1.target_system , packet1.target_component , packet1.state , packet1.result );
    mavlink_msg_gse_relay_status_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_relay_status_pack_chan(system_id, component_id, MAVLINK_COMM_0, &msg , packet1.next_token , packet1.request_token , packet1.remaining_ms , packet1.target_system , packet1.target_component , packet1.state , packet1.result );
    mavlink_msg_gse_relay_status_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
        mavlink_msg_to_send_buffer(buffer, &msg);
        for (i=0; i<mavlink_msg_get_send_buffer_length(&msg); i++) {
            comm_send_ch(MAVLINK_COMM_0, buffer[i]);
        }
    mavlink_msg_gse_relay_status_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_gse_relay_status_send(MAVLINK_COMM_1 , packet1.next_token , packet1.request_token , packet1.remaining_ms , packet1.target_system , packet1.target_component , packet1.state , packet1.result );
    mavlink_msg_gse_relay_status_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

#ifdef MAVLINK_HAVE_GET_MESSAGE_INFO
    MAVLINK_ASSERT(mavlink_get_message_info_by_name("GSE_RELAY_STATUS") != NULL);
    MAVLINK_ASSERT(mavlink_get_message_info_by_id(MAVLINK_MSG_ID_GSE_RELAY_STATUS) != NULL);
#endif
}

static void mavlink_test_daq_load_cell(uint8_t system_id, uint8_t component_id, mavlink_message_t *last_msg)
{
#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
    mavlink_status_t *status = mavlink_get_channel_status(MAVLINK_COMM_0);
        if ((status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) && MAVLINK_MSG_ID_DAQ_LOAD_CELL >= 256) {
            return;
        }
#endif
    mavlink_message_t msg;
        uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
        uint16_t i;
    mavlink_daq_load_cell_t packet_in = {
        963497464,963497672,963497880,963498088,963498296,963498504,963498712,89
    };
    mavlink_daq_load_cell_t packet1, packet2;
        memset(&packet1, 0, sizeof(packet1));
        packet1.sequence = packet_in.sequence;
        packet1.time_boot_ms = packet_in.time_boot_ms;
        packet1.sample_time_ms = packet_in.sample_time_ms;
        packet1.raw = packet_in.raw;
        packet1.input_uv = packet_in.input_uv;
        packet1.force_mn = packet_in.force_mn;
        packet1.error = packet_in.error;
        packet1.flags = packet_in.flags;


#ifdef MAVLINK_STATUS_FLAG_OUT_MAVLINK1
        if (status->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1) {
           // cope with extensions
           memset(MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN + (char *)&packet1, 0, sizeof(packet1)-MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN);
        }
#endif
        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_load_cell_encode(system_id, component_id, &msg, &packet1);
    mavlink_msg_daq_load_cell_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_load_cell_pack(system_id, component_id, &msg , packet1.sequence , packet1.time_boot_ms , packet1.sample_time_ms , packet1.raw , packet1.input_uv , packet1.force_mn , packet1.error , packet1.flags );
    mavlink_msg_daq_load_cell_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_load_cell_pack_chan(system_id, component_id, MAVLINK_COMM_0, &msg , packet1.sequence , packet1.time_boot_ms , packet1.sample_time_ms , packet1.raw , packet1.input_uv , packet1.force_mn , packet1.error , packet1.flags );
    mavlink_msg_daq_load_cell_decode(&msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
        mavlink_msg_to_send_buffer(buffer, &msg);
        for (i=0; i<mavlink_msg_get_send_buffer_length(&msg); i++) {
            comm_send_ch(MAVLINK_COMM_0, buffer[i]);
        }
    mavlink_msg_daq_load_cell_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

        memset(&packet2, 0, sizeof(packet2));
    mavlink_msg_daq_load_cell_send(MAVLINK_COMM_1 , packet1.sequence , packet1.time_boot_ms , packet1.sample_time_ms , packet1.raw , packet1.input_uv , packet1.force_mn , packet1.error , packet1.flags );
    mavlink_msg_daq_load_cell_decode(last_msg, &packet2);
        MAVLINK_ASSERT(memcmp(&packet1, &packet2, sizeof(packet1)) == 0);

#ifdef MAVLINK_HAVE_GET_MESSAGE_INFO
    MAVLINK_ASSERT(mavlink_get_message_info_by_name("DAQ_LOAD_CELL") != NULL);
    MAVLINK_ASSERT(mavlink_get_message_info_by_id(MAVLINK_MSG_ID_DAQ_LOAD_CELL) != NULL);
#endif
}

static void mavlink_test_gse(uint8_t system_id, uint8_t component_id, mavlink_message_t *last_msg)
{
    mavlink_test_gse_status(system_id, component_id, last_msg);
    mavlink_test_daq_sensors(system_id, component_id, last_msg);
    mavlink_test_daq_control(system_id, component_id, last_msg);
    mavlink_test_daq_control_ack(system_id, component_id, last_msg);
    mavlink_test_gse_relay_control(system_id, component_id, last_msg);
    mavlink_test_gse_relay_status(system_id, component_id, last_msg);
    mavlink_test_daq_load_cell(system_id, component_id, last_msg);
}

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // GSE_TESTSUITE_H
