#ifndef __DINPUT_MAYFLASH_H__
#define __DINPUT_MAYFLASH_H__

#include <psp2kern/ctrl.h>
#include "dpad_angle.h"

// Mayflash SS/N64/PS2 3-in-1 Adapter (VID: 0x0925, PID: 0x1700)
#define MAYFLASH_TWIST_DEADZONE     8
#define MAYFLASH_TRIGGER_THRESHOLD  10
#define MAYFLASH_L1_THRESHOLD       20

uint8_t mayflash_processReport(Controller *c, size_t length)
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

    uint8_t ax0 = c->buffer[3]; // DS Left X  / neGcon Analog II
    uint8_t ax1 = c->buffer[4]; // DS Left Y  / neGcon L
    uint8_t ax2 = c->buffer[5]; // DS Right X / neGcon Twist
    uint8_t ax3 = c->buffer[6]; // DS Right Y / neGcon Analog I

    // Auto-detect neGcon vs. DualShock (Digital & Analog)
    if (ax0 < 0x10 && ax1 < 0x10 && ax3 < 0x10 && ax2 > 0x60 && ax2 < 0xA0)
    {
        is_ds_mode = 0;
    }
    else if (ax2 == 0x80 && ax3 == 0x80)
    {
        is_ds_mode = 1;
    }
    else if (bit(c->buffer, 2) || bit(c->buffer, 3) || // Cross, Square
             bit(c->buffer, 4) || bit(c->buffer, 5) || // L2, L1
             bit(c->buffer, 6) ||                      // R2
             bit(c->buffer + 1, 1) || bit(c->buffer + 1, 2) || bit(c->buffer + 1, 3)) // Select, L3, R3
    {
        is_ds_mode = 1;
    }

    if (!is_ds_mode)
    {
        // --- Namco neGcon ---
        process_dpad_angle(c, 2);

        if (bit(c->buffer, 0))
            c->controlData.buttons |= SCE_CTRL_TRIANGLE; // B
        if (bit(c->buffer, 1))
            c->controlData.buttons |= SCE_CTRL_CIRCLE;   // A
        if (bit(c->buffer, 7))
            c->controlData.buttons |= SCE_CTRL_R1;       // R
        if (bit(c->buffer + 1, 0))
            c->controlData.buttons |= SCE_CTRL_START;    // Start

        // Twist -> Left Stick X
        c->controlData.leftX = (ax2 > (0x80 - MAYFLASH_TWIST_DEADZONE) &&
                                ax2 < (0x80 + MAYFLASH_TWIST_DEADZONE)) ? 0x80 : ax2;
        c->controlData.leftY = 0x80;

        // Analog Button I -> R2
        c->controlData.rt = ax3;
        if (c->controlData.rt > MAYFLASH_TRIGGER_THRESHOLD)
            c->controlData.buttons |= SCE_CTRL_RTRIGGER;

        // Analog Button II -> L2
        c->controlData.lt = ax0;
        if (c->controlData.lt > MAYFLASH_TRIGGER_THRESHOLD)
            c->controlData.buttons |= SCE_CTRL_LTRIGGER;

        // Analog L Shoulder -> L1 + Right Stick Y-
        c->controlData.rightX = 0x80;
        c->controlData.rightY = (uint8_t)(0x80 - (ax1 / 2));
        if (ax1 > MAYFLASH_L1_THRESHOLD)
            c->controlData.buttons |= SCE_CTRL_L1;

        // PS/Home combo: R + Start + D-Pad Up
        if (bit(c->buffer, 7) && bit(c->buffer + 1, 0) && (c->controlData.buttons & SCE_CTRL_UP))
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

        if (bit(c->buffer, 5))
            c->controlData.buttons |= SCE_CTRL_L1;
        if (bit(c->buffer, 7))
            c->controlData.buttons |= SCE_CTRL_R1;

        if (bit(c->buffer, 4))
        {
            c->controlData.buttons |= SCE_CTRL_LTRIGGER;
            c->controlData.lt = 0xFF;
        }

        if (bit(c->buffer, 6))
        {
            c->controlData.buttons |= SCE_CTRL_RTRIGGER;
            c->controlData.rt = 0xFF;
        }

        if (bit(c->buffer + 1, 2))
            c->controlData.buttons |= SCE_CTRL_L3;
        if (bit(c->buffer + 1, 3))
            c->controlData.buttons |= SCE_CTRL_R3;

        if (bit(c->buffer + 1, 0))
            c->controlData.buttons |= SCE_CTRL_START;
        if (bit(c->buffer + 1, 1))
            c->controlData.buttons |= SCE_CTRL_SELECT;

        // PS/Home combo: L1 + R1 + Start
        if (bit(c->buffer, 5) && bit(c->buffer, 7) && bit(c->buffer + 1, 0))
        {
            c->controlData.buttons |= SCE_CTRL_PSBUTTON;
            c->controlData.buttons &= ~SCE_CTRL_START;
        }

        // Digital mode (Analog LED off) vs. Analog mode (Analog LED on)
        if (ax2 == 0x80 && ax3 == 0x80)
        {
            if (ax0 == 0x00)
                c->controlData.buttons |= SCE_CTRL_LEFT;
            else if (ax0 == 0xFF)
                c->controlData.buttons |= SCE_CTRL_RIGHT;

            if (ax1 == 0x00)
                c->controlData.buttons |= SCE_CTRL_UP;
            else if (ax1 == 0xFF)
                c->controlData.buttons |= SCE_CTRL_DOWN;

            c->controlData.leftX  = 0x80;
            c->controlData.leftY  = 0x80;
            c->controlData.rightX = 0x80;
            c->controlData.rightY = 0x80;
        }
        else
        {
            process_dpad_angle(c, 2);

            c->controlData.leftX  = ax0;
            c->controlData.leftY  = ax1;
            c->controlData.rightX = ax2;
            c->controlData.rightY = ax3;
        }
    }

    return 1;
}

#endif