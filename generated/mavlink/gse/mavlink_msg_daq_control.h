#pragma once
// MESSAGE DAQ_CONTROL PACKING

#include <stdint.h>

#define MAVLINK_MSG_ID_DAQ_CONTROL 42002


typedef struct __mavlink_daq_control_t {
 uint32_t request_id; /*<  Unique operation ID from the ground app.*/
 uint8_t target_system; /*<  GSE system ID.*/
 uint8_t target_component; /*<  GSE component ID.*/
 uint8_t action; /*<  Requested operation.*/
} mavlink_daq_control_t;

#define MAVLINK_MSG_ID_DAQ_CONTROL_LEN 7
#define MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN 7
#define MAVLINK_MSG_ID_42002_LEN 7
#define MAVLINK_MSG_ID_42002_MIN_LEN 7

#define MAVLINK_MSG_ID_DAQ_CONTROL_CRC 199
#define MAVLINK_MSG_ID_42002_CRC 199



#if MAVLINK_COMMAND_24BIT
#define MAVLINK_MESSAGE_INFO_DAQ_CONTROL { \
    42002, \
    "DAQ_CONTROL", \
    4, \
    {  { "request_id", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_daq_control_t, request_id) }, \
         { "target_system", NULL, MAVLINK_TYPE_UINT8_T, 0, 4, offsetof(mavlink_daq_control_t, target_system) }, \
         { "target_component", NULL, MAVLINK_TYPE_UINT8_T, 0, 5, offsetof(mavlink_daq_control_t, target_component) }, \
         { "action", NULL, MAVLINK_TYPE_UINT8_T, 0, 6, offsetof(mavlink_daq_control_t, action) }, \
         } \
}
#else
#define MAVLINK_MESSAGE_INFO_DAQ_CONTROL { \
    "DAQ_CONTROL", \
    4, \
    {  { "request_id", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_daq_control_t, request_id) }, \
         { "target_system", NULL, MAVLINK_TYPE_UINT8_T, 0, 4, offsetof(mavlink_daq_control_t, target_system) }, \
         { "target_component", NULL, MAVLINK_TYPE_UINT8_T, 0, 5, offsetof(mavlink_daq_control_t, target_component) }, \
         { "action", NULL, MAVLINK_TYPE_UINT8_T, 0, 6, offsetof(mavlink_daq_control_t, action) }, \
         } \
}
#endif

/**
 * @brief Pack a daq_control message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 *
 * @param request_id  Unique operation ID from the ground app.
 * @param target_system  GSE system ID.
 * @param target_component  GSE component ID.
 * @param action  Requested operation.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_control_pack(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg,
                               uint32_t request_id, uint8_t target_system, uint8_t target_component, uint8_t action)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_CONTROL_LEN];
    _mav_put_uint32_t(buf, 0, request_id);
    _mav_put_uint8_t(buf, 4, target_system);
    _mav_put_uint8_t(buf, 5, target_component);
    _mav_put_uint8_t(buf, 6, action);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_CONTROL_LEN);
#else
    mavlink_daq_control_t packet;
    packet.request_id = request_id;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.action = action;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_CONTROL_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_CONTROL;
    return mavlink_finalize_message(msg, system_id, component_id, MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_CRC);
}

/**
 * @brief Pack a daq_control message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 *
 * @param request_id  Unique operation ID from the ground app.
 * @param target_system  GSE system ID.
 * @param target_component  GSE component ID.
 * @param action  Requested operation.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_control_pack_status(uint8_t system_id, uint8_t component_id, mavlink_status_t *_status, mavlink_message_t* msg,
                               uint32_t request_id, uint8_t target_system, uint8_t target_component, uint8_t action)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_CONTROL_LEN];
    _mav_put_uint32_t(buf, 0, request_id);
    _mav_put_uint8_t(buf, 4, target_system);
    _mav_put_uint8_t(buf, 5, target_component);
    _mav_put_uint8_t(buf, 6, action);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_CONTROL_LEN);
#else
    mavlink_daq_control_t packet;
    packet.request_id = request_id;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.action = action;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_CONTROL_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_CONTROL;
#if MAVLINK_CRC_EXTRA
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_CRC);
#else
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_LEN);
#endif
}

/**
 * @brief Pack a daq_control message on a channel
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param request_id  Unique operation ID from the ground app.
 * @param target_system  GSE system ID.
 * @param target_component  GSE component ID.
 * @param action  Requested operation.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_control_pack_chan(uint8_t system_id, uint8_t component_id, uint8_t chan,
                               mavlink_message_t* msg,
                                   uint32_t request_id,uint8_t target_system,uint8_t target_component,uint8_t action)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_CONTROL_LEN];
    _mav_put_uint32_t(buf, 0, request_id);
    _mav_put_uint8_t(buf, 4, target_system);
    _mav_put_uint8_t(buf, 5, target_component);
    _mav_put_uint8_t(buf, 6, action);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_CONTROL_LEN);
#else
    mavlink_daq_control_t packet;
    packet.request_id = request_id;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.action = action;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_CONTROL_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_CONTROL;
    return mavlink_finalize_message_chan(msg, system_id, component_id, chan, MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_CRC);
}

/**
 * @brief Encode a daq_control struct
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 * @param daq_control C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_control_encode(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg, const mavlink_daq_control_t* daq_control)
{
    return mavlink_msg_daq_control_pack(system_id, component_id, msg, daq_control->request_id, daq_control->target_system, daq_control->target_component, daq_control->action);
}

/**
 * @brief Encode a daq_control struct on a channel
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param daq_control C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_control_encode_chan(uint8_t system_id, uint8_t component_id, uint8_t chan, mavlink_message_t* msg, const mavlink_daq_control_t* daq_control)
{
    return mavlink_msg_daq_control_pack_chan(system_id, component_id, chan, msg, daq_control->request_id, daq_control->target_system, daq_control->target_component, daq_control->action);
}

/**
 * @brief Encode a daq_control struct with provided status structure
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 * @param daq_control C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_control_encode_status(uint8_t system_id, uint8_t component_id, mavlink_status_t* _status, mavlink_message_t* msg, const mavlink_daq_control_t* daq_control)
{
    return mavlink_msg_daq_control_pack_status(system_id, component_id, _status, msg,  daq_control->request_id, daq_control->target_system, daq_control->target_component, daq_control->action);
}

/**
 * @brief Send a daq_control message
 * @param chan MAVLink channel to send the message
 *
 * @param request_id  Unique operation ID from the ground app.
 * @param target_system  GSE system ID.
 * @param target_component  GSE component ID.
 * @param action  Requested operation.
 */
#ifdef MAVLINK_USE_CONVENIENCE_FUNCTIONS

static inline void mavlink_msg_daq_control_send(mavlink_channel_t chan, uint32_t request_id, uint8_t target_system, uint8_t target_component, uint8_t action)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_CONTROL_LEN];
    _mav_put_uint32_t(buf, 0, request_id);
    _mav_put_uint8_t(buf, 4, target_system);
    _mav_put_uint8_t(buf, 5, target_component);
    _mav_put_uint8_t(buf, 6, action);

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_CONTROL, buf, MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_CRC);
#else
    mavlink_daq_control_t packet;
    packet.request_id = request_id;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.action = action;

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_CONTROL, (const char *)&packet, MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_CRC);
#endif
}

/**
 * @brief Send a daq_control message
 * @param chan MAVLink channel to send the message
 * @param struct The MAVLink struct to serialize
 */
static inline void mavlink_msg_daq_control_send_struct(mavlink_channel_t chan, const mavlink_daq_control_t* daq_control)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    mavlink_msg_daq_control_send(chan, daq_control->request_id, daq_control->target_system, daq_control->target_component, daq_control->action);
#else
    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_CONTROL, (const char *)daq_control, MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_CRC);
#endif
}

#if MAVLINK_MSG_ID_DAQ_CONTROL_LEN <= MAVLINK_MAX_PAYLOAD_LEN
/*
  This variant of _send() can be used to save stack space by reusing
  memory from the receive buffer.  The caller provides a
  mavlink_message_t which is the size of a full mavlink message. This
  is usually the receive buffer for the channel, and allows a reply to an
  incoming message with minimum stack space usage.
 */
static inline void mavlink_msg_daq_control_send_buf(mavlink_message_t *msgbuf, mavlink_channel_t chan,  uint32_t request_id, uint8_t target_system, uint8_t target_component, uint8_t action)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char *buf = (char *)msgbuf;
    _mav_put_uint32_t(buf, 0, request_id);
    _mav_put_uint8_t(buf, 4, target_system);
    _mav_put_uint8_t(buf, 5, target_component);
    _mav_put_uint8_t(buf, 6, action);

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_CONTROL, buf, MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_CRC);
#else
    mavlink_daq_control_t *packet = (mavlink_daq_control_t *)msgbuf;
    packet->request_id = request_id;
    packet->target_system = target_system;
    packet->target_component = target_component;
    packet->action = action;

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_CONTROL, (const char *)packet, MAVLINK_MSG_ID_DAQ_CONTROL_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_CRC);
#endif
}
#endif

#endif

// MESSAGE DAQ_CONTROL UNPACKING


/**
 * @brief Get field request_id from daq_control message
 *
 * @return  Unique operation ID from the ground app.
 */
static inline uint32_t mavlink_msg_daq_control_get_request_id(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  0);
}

/**
 * @brief Get field target_system from daq_control message
 *
 * @return  GSE system ID.
 */
static inline uint8_t mavlink_msg_daq_control_get_target_system(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  4);
}

/**
 * @brief Get field target_component from daq_control message
 *
 * @return  GSE component ID.
 */
static inline uint8_t mavlink_msg_daq_control_get_target_component(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  5);
}

/**
 * @brief Get field action from daq_control message
 *
 * @return  Requested operation.
 */
static inline uint8_t mavlink_msg_daq_control_get_action(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  6);
}

/**
 * @brief Decode a daq_control message into a struct
 *
 * @param msg The message to decode
 * @param daq_control C-struct to decode the message contents into
 */
static inline void mavlink_msg_daq_control_decode(const mavlink_message_t* msg, mavlink_daq_control_t* daq_control)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    daq_control->request_id = mavlink_msg_daq_control_get_request_id(msg);
    daq_control->target_system = mavlink_msg_daq_control_get_target_system(msg);
    daq_control->target_component = mavlink_msg_daq_control_get_target_component(msg);
    daq_control->action = mavlink_msg_daq_control_get_action(msg);
#else
        uint8_t len = msg->len < MAVLINK_MSG_ID_DAQ_CONTROL_LEN? msg->len : MAVLINK_MSG_ID_DAQ_CONTROL_LEN;
        memset(daq_control, 0, MAVLINK_MSG_ID_DAQ_CONTROL_LEN);
    memcpy(daq_control, _MAV_PAYLOAD(msg), len);
#endif
}
