#ifndef __DINPUT_PCL_PSX_CV02_H__
#define __DINPUT_PCL_PSX_CV02_H__

#include <psp2kern/ctrl.h>
#include "dpad_angle.h"

// PCL PSX-CV02 PS1/PS2 to USB Adapter (VID: 0x0e8f, PID: 0x1006)
#define PCL_TWIST_DEADZONE     8
#define PCL_TRIGGER_THRESHOLD  10
#define PCL_L1_THRESHOLD       20

uint8_t pcl_psx_cv02_processReport(Controller *c, size_t length)
{
    static int last_device_id = -1;
    static uint8_t is_ds_mode = 0;

    if (length < 7)
        return 1;

    // Reset to neGcon default when the USB adapter is reconnected
    if (c->device_id != last_device_id)
    {
        last_device_id = c->device_id;
        is_ds_mode = 0;
    }

    uint8_t ax0 = *(c->buffer + 1); // DS Right Y / neGcon Analog I
    uint8_t ax1 = *(c->buffer + 2); // DS Right X / neGcon Twist
    uint8_t ax2 = *(c->buffer + 3); // DS Left X  / neGcon Analog II
    uint8_t ax3 = *(c->buffer + 4); // DS Left Y  / neGcon L

    // D-Pad (Byte 5 lower nibble - shared across all PSX controllers)
    process_dpad_angle(c, 5);

    // Auto-detect neGcon vs. DualShock (Digital & Analog)
    // neGcon resting signature: ax0, ax2, ax3 all near 0x01 (< 0x10) while ax1 (Twist) is centered (~0x80)
    if (ax0 < 0x10 && ax2 < 0x10 && ax3 < 0x10 && ax1 > 0x60 && ax1 < 0xA0)
    {
        is_ds_mode = 0;
    }
    // DualShock Digital mode (right stick axes ax1 and ax0 locked at exact 0x80)
    else if (ax1 == 0x80 && ax0 == 0x80)
    {
        is_ds_mode = 1;
    }
    // DualShock Analog mode (detected via DS-only buttons so neGcon analog pulls never flip modes)
    else if (bit(c->buffer + 5, 6) || bit(c->buffer + 5, 7) || // Cross, Square
             bit(c->buffer + 6, 0) || bit(c->buffer + 6, 1) || // L2, R2
             bit(c->buffer + 6, 2) || bit(c->buffer + 6, 4) || // L1, Select
             bit(c->buffer + 6, 6) || bit(c->buffer + 6, 7))   // L3, R3
    {
        is_ds_mode = 1;
    }

    if (!is_ds_mode)
    {
        // --- Namco neGcon ---
        if (bit(c->buffer + 5, 4))
            c->controlData.buttons |= SCE_CTRL_TRIANGLE; // B
        if (bit(c->buffer + 5, 5))
            c->controlData.buttons |= SCE_CTRL_CIRCLE;   // A
        if (bit(c->buffer + 6, 3))
            c->controlData.buttons |= SCE_CTRL_R1;       // R
        if (bit(c->buffer + 6, 5))
            c->controlData.buttons |= SCE_CTRL_START;    // Start

        // Twist (ax1) -> Left Stick X
        c->controlData.leftX = (ax1 > (0x80 - PCL_TWIST_DEADZONE) &&
                                ax1 < (0x80 + PCL_TWIST_DEADZONE)) ? 0x80 : ax1;
        c->controlData.leftY = 0x80;

        // Analog Button I (ax0) -> R2 Analog
        c->controlData.rt = (ax0 <= 0x01) ? 0 : ax0;
        if (c->controlData.rt > PCL_TRIGGER_THRESHOLD)
            c->controlData.buttons |= SCE_CTRL_RTRIGGER;

        // Analog Button II (ax2) -> L2 Analog
        c->controlData.lt = (ax2 <= 0x01) ? 0 : ax2;
        if (c->controlData.lt > PCL_TRIGGER_THRESHOLD)
            c->controlData.buttons |= SCE_CTRL_LTRIGGER;

        // Analog L Shoulder (ax3) -> L1 + Right Stick Y-
        uint8_t l_val = (ax3 <= 0x01) ? 0 : ax3;
        c->controlData.rightX = 0x80;
        c->controlData.rightY = (uint8_t)(0x80 - (l_val / 2));
        if (l_val > PCL_L1_THRESHOLD)
            c->controlData.buttons |= SCE_CTRL_L1;

        // PS/Home combo: L + R + Start
        if (l_val > PCL_L1_THRESHOLD && bit(c->buffer + 6, 3) && bit(c->buffer + 6, 5))
        {
            c->controlData.buttons |= SCE_CTRL_PSBUTTON;
            c->controlData.buttons &= ~SCE_CTRL_START;
        }
    }
    else
    {
        // --- Standard PS1 Digital / DualShock 1 / DualShock 2 ---
        if (bit(c->buffer + 5, 4))
            c->controlData.buttons |= SCE_CTRL_TRIANGLE;
        if (bit(c->buffer + 5, 5))
            c->controlData.buttons |= SCE_CTRL_CIRCLE;
        if (bit(c->buffer + 5, 6))
            c->controlData.buttons |= SCE_CTRL_CROSS;
        if (bit(c->buffer + 5, 7))
            c->controlData.buttons |= SCE_CTRL_SQUARE;

        if (bit(c->buffer + 6, 2))
            c->controlData.buttons |= SCE_CTRL_L1;
        if (bit(c->buffer + 6, 3))
            c->controlData.buttons |= SCE_CTRL_R1;

        if (bit(c->buffer + 6, 0))
        {
            c->controlData.buttons |= SCE_CTRL_LTRIGGER;
            c->controlData.lt = 0xFF;
        }

        if (bit(c->buffer + 6, 1))
        {
            c->controlData.buttons |= SCE_CTRL_RTRIGGER;
            c->controlData.rt = 0xFF;
        }

        if (bit(c->buffer + 6, 4))
            c->controlData.buttons |= SCE_CTRL_SELECT;
        if (bit(c->buffer + 6, 5))
            c->controlData.buttons |= SCE_CTRL_START;

        if (bit(c->buffer + 6, 6))
            c->controlData.buttons |= SCE_CTRL_L3;
        if (bit(c->buffer + 6, 7))
            c->controlData.buttons |= SCE_CTRL_R3;

        // PS/Home combo: L1 + R1 + Start
        if (bit(c->buffer + 6, 2) && bit(c->buffer + 6, 3) && bit(c->buffer + 6, 5))
        {
            c->controlData.buttons |= SCE_CTRL_PSBUTTON;
            c->controlData.buttons &= ~SCE_CTRL_START;
        }

        // Digital mode (Analog LED off) vs. Analog mode (Analog LED on)
        if (ax1 == 0x80 && ax0 == 0x80)
        {
            if (ax2 == 0x00)
                c->controlData.buttons |= SCE_CTRL_LEFT;
            else if (ax2 == 0xFF)
                c->controlData.buttons |= SCE_CTRL_RIGHT;

            if (ax3 == 0x00)
                c->controlData.buttons |= SCE_CTRL_UP;
            else if (ax3 == 0xFF)
                c->controlData.buttons |= SCE_CTRL_DOWN;

            c->controlData.leftX  = 0x80;
            c->controlData.leftY  = 0x80;
            c->controlData.rightX = 0x80;
            c->controlData.rightY = 0x80;
        }
        else
        {
            c->controlData.leftX  = ax2;
            c->controlData.leftY  = ax3;
            c->controlData.rightX = ax1;
            c->controlData.rightY = ax0;
        }
    }

    return 1;
}

#endif