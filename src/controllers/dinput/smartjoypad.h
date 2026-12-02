#ifndef __DINPUT_SMARTJOYPAD_H__
#define __DINPUT_SMARTJOYPAD_H__

#include <psp2kern/ctrl.h>

// SmartJoy PAD PS1/PS2 to USB Adapter
#define SMARTJOY_TWIST_DEADZONE     8
#define SMARTJOY_TRIGGER_THRESHOLD  10
#define SMARTJOY_L1_THRESHOLD       20

uint8_t smartjoypad_processReport(Controller *c, size_t length)
{
    static int last_device_id = -1;
    static uint8_t is_ds_mode = 0;

    if (length < 6)
        return 1;

    // Reset to neGcon default when the USB adapter is reconnected
    if (c->device_id != last_device_id)
    {
        last_device_id = c->device_id;
        is_ds_mode = 0;
    }

    uint8_t ax0 = *(c->buffer + 2); // DS Left X  / neGcon Twist
    uint8_t ax1 = *(c->buffer + 3); // DS Left Y  / neGcon Analog I
    uint8_t ax2 = *(c->buffer + 4); // DS Right X / neGcon Analog II
    uint8_t ax3 = *(c->buffer + 5); // DS Right Y / neGcon L

    // D-Pad (shared across all PSX controllers)
    if (bit(c->buffer + 1, 4))
        c->controlData.buttons |= SCE_CTRL_UP;
    if (bit(c->buffer + 1, 5))
        c->controlData.buttons |= SCE_CTRL_RIGHT;
    if (bit(c->buffer + 1, 6))
        c->controlData.buttons |= SCE_CTRL_DOWN;
    if (bit(c->buffer + 1, 7))
        c->controlData.buttons |= SCE_CTRL_LEFT;

    // Auto-detect neGcon vs. DualShock (Digital & Analog)
    // neGcon resting state: ax1, ax2, ax3 all near 0x00 while ax0 (Twist) is centered (~0x80)
    if (ax1 < 0x10 && ax2 < 0x10 && ax3 < 0x10 && ax0 > 0x60 && ax0 < 0xA0)
    {
        is_ds_mode = 0;
    }
    // DualShock Digital mode (right stick locked at exact 0x80)
    else if (ax2 == 0x80 && ax3 == 0x80)
    {
        is_ds_mode = 1;
    }
    // DualShock Analog mode (detected only by DualShock-only buttons: L2, R2, Select, L3, R3)
    // Note: Do not check Cross, Square, or L1 here because SmartJoy triggers them on neGcon analog pulls
    else if (bit(c->buffer, 4) || bit(c->buffer, 5) ||
             bit(c->buffer + 1, 0) || bit(c->buffer + 1, 2) || bit(c->buffer + 1, 3))
    {
        is_ds_mode = 1;
    }

    if (!is_ds_mode)
    {
        // --- Namco neGcon ---
        // When no controller is plugged into the adapter, all 4 axes float to 0xFF
        if (ax0 == 0xFF && ax1 == 0xFF && ax2 == 0xFF && ax3 == 0xFF)
        {
            c->controlData.leftX  = 0x80;
            c->controlData.leftY  = 0x80;
            c->controlData.rightX = 0x80;
            c->controlData.rightY = 0x80;
            c->controlData.lt     = 0;
            c->controlData.rt     = 0;
            return 1;
        }
		// --- Namco neGcon ---
        if (bit(c->buffer, 0))
            c->controlData.buttons |= SCE_CTRL_TRIANGLE; // B
        if (bit(c->buffer, 1))
            c->controlData.buttons |= SCE_CTRL_CIRCLE;   // A
        if (bit(c->buffer, 7))
            c->controlData.buttons |= SCE_CTRL_R1;       // R
        if (bit(c->buffer + 1, 1))
            c->controlData.buttons |= SCE_CTRL_START;    // Start

        // Twist (ax0) -> Left Stick X
        c->controlData.leftX = (ax0 > (0x80 - SMARTJOY_TWIST_DEADZONE) &&
                                ax0 < (0x80 + SMARTJOY_TWIST_DEADZONE)) ? 0x80 : ax0;
        c->controlData.leftY = 0x80;

        // Analog Button I (ax1) -> R2 Analog (suppressing SmartJoy's auto-Cross bit)
        c->controlData.rt = ax1;
        if (c->controlData.rt > SMARTJOY_TRIGGER_THRESHOLD)
            c->controlData.buttons |= SCE_CTRL_RTRIGGER;

        // Analog Button II (ax2) -> L2 Analog (suppressing SmartJoy's auto-Square bit)
        c->controlData.lt = ax2;
        if (c->controlData.lt > SMARTJOY_TRIGGER_THRESHOLD)
            c->controlData.buttons |= SCE_CTRL_LTRIGGER;

        // Analog L Shoulder (ax3) -> L1 + Right Stick Y-
        c->controlData.rightX = 0x80;
        c->controlData.rightY = (uint8_t)(0x80 - (ax3 / 2));
        if (ax3 > SMARTJOY_L1_THRESHOLD || bit(c->buffer, 6))
            c->controlData.buttons |= SCE_CTRL_L1;

        // PS/Home combo: R + Start + D-Pad Up
        if (bit(c->buffer, 7) && bit(c->buffer + 1, 1) && bit(c->buffer + 1, 4))
        {
            c->controlData.buttons |= SCE_CTRL_PSBUTTON;
            c->controlData.buttons &= ~(SCE_CTRL_START | SCE_CTRL_UP);
        }
    }
    else
    {
        // --- Standard PS1 Digital / DualShock 1 / DualShock 2 ---
        if (bit(c->buffer, 0))
            c->controlData.buttons |= SCE_CTRL_TRIANGLE;
        if (bit(c->buffer, 1))
            c->controlData.buttons |= SCE_CTRL_CIRCLE;
        if (bit(c->buffer, 2))
            c->controlData.buttons |= SCE_CTRL_CROSS;
        if (bit(c->buffer, 3))
            c->controlData.buttons |= SCE_CTRL_SQUARE;

        if (bit(c->buffer, 6))
            c->controlData.buttons |= SCE_CTRL_L1;
        if (bit(c->buffer, 7))
            c->controlData.buttons |= SCE_CTRL_R1;

        if (bit(c->buffer, 4))
        {
            c->controlData.buttons |= SCE_CTRL_LTRIGGER;
            c->controlData.lt = 0xFF;
        }

        if (bit(c->buffer, 5))
        {
            c->controlData.buttons |= SCE_CTRL_RTRIGGER;
            c->controlData.rt = 0xFF;
        }

        if (bit(c->buffer + 1, 2))
            c->controlData.buttons |= SCE_CTRL_L3;
        if (bit(c->buffer + 1, 3))
            c->controlData.buttons |= SCE_CTRL_R3;

        if (bit(c->buffer + 1, 0))
            c->controlData.buttons |= SCE_CTRL_SELECT;
        if (bit(c->buffer + 1, 1))
            c->controlData.buttons |= SCE_CTRL_START;

        // PS/Home combo: L1 + R1 + Start
        if (bit(c->buffer, 6) && bit(c->buffer, 7) && bit(c->buffer + 1, 1))
        {
            c->controlData.buttons |= SCE_CTRL_PSBUTTON;
            c->controlData.buttons &= ~SCE_CTRL_START;
        }

        // Left & Right Analog Sticks
        // In Digital mode (Analog LED off), SmartJoy mirrors D-pad onto both sticks (0x00/0x80/0xFF)
        if ((ax0 == 0x00 || ax0 == 0x80 || ax0 == 0xFF) &&
            (ax1 == 0x00 || ax1 == 0x80 || ax1 == 0xFF) &&
            (ax2 == 0x00 || ax2 == 0x80 || ax2 == 0xFF) &&
            (ax3 == 0x00 || ax3 == 0x80 || ax3 == 0xFF))
        {
            c->controlData.leftX  = 0x80;
            c->controlData.leftY  = 0x80;
            c->controlData.rightX = 0x80;
            c->controlData.rightY = 0x80;
        }
        else
        {
            c->controlData.leftX  = ax0;
            c->controlData.leftY  = ax1;
            c->controlData.rightX = ax2;
            c->controlData.rightY = ax3;
        }
    }

    return 1;
}

void smartjoypad_setRumble(Controller *c, uint8_t small, uint8_t large)
{
    static uint8_t rumblecmd[64] __attribute__((aligned(64))) = {0x01, 0x00, 0x00, 0x00};
    static int last_rumble_dev = -1;
    static SceUID control_pipe_id = -1;

    *(rumblecmd + 0) = 0x01;
    *(rumblecmd + 1) = 0x00;
    *(rumblecmd + 2) = (small > 0) ? 0x01 : 0x00;
    *(rumblecmd + 3) = large;

    if (c->pipe_out > 0)
    {
        usb_write(c, rumblecmd, 4);
    }
    else
    {
        if (c->device_id != last_rumble_dev)
        {
            last_rumble_dev = c->device_id;
            control_pipe_id = ksceUsbdOpenPipe(c->device_id, NULL);
        }

        if (control_pipe_id > 0)
        {
            SceUsbdDeviceRequest dr;
            dr.bmRequestType = 0x21; // Host-to-device, Class, Interface
            dr.bRequest      = 0x09; // HID SET_REPORT
            dr.wValue        = (0x02 << 8) | 0x01; // Output report (0x02), Report ID 1 (0x01)
            dr.wIndex        = 0;
            dr.wLength       = 4;
            ksceUsbdControlTransfer(control_pipe_id, &dr, rumblecmd, NULL, NULL);
        }
    }
}


#endif