#pragma once

// host stand-in for the two dispatcher types gatt_event.c names

typedef enum {
    BleEventNotAck,
    BleEventAckFlowEnable,
} BleEventAckStatus;

typedef void* GapSvcEventHandler;
GapSvcEventHandler* ble_event_dispatcher_register_svc_handler(
    BleEventAckStatus (*handler)(void*, void*), void* context);
void ble_event_dispatcher_unregister_svc_handler(GapSvcEventHandler* handler);
