#ifndef __DINPUT_P2TOP3CONVERTER_H__
#define __DINPUT_P2TOP3CONVERTER_H__

#include <psp2kern/ctrl.h>
#include "dpad_angle.h"

// Dual PSX / PS2 to PS3 USB Adapter (VID: 0x0810, PID: 0x0001 / 0x0003)
#define P2TOP3_TWIST_DEADZONE     8
#define P2TOP3_ANALOG_DEADZONE    8
#define P2TOP3_TRIGGER_THRESHOLD  10
#define P2TOP3_L1_THRESHOLD       20

uint8_t p2top3converter_processReport(Controller *c, size_t length)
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

    uint8_t ry = *(c->buffer + 1); // DS Right Y / neGcon L (0xFF resting -> 0x00 pulled)
    uint8_t rx = *(c->buffer + 2); // DS Right X / neGcon Unused (0x00)
    uint8_t lx = *(c->buffer + 3); // DS Left X  / neGcon Twist (0x80 centered)
    uint8_t ly = *(c->buffer + 4); // DS Left Y  / neGcon Analog I (0x80->0x00) & II (0x80->0xFF)

    // D-Pad (Byte 5 lower nibble - shared across all PSX controllers)
    process_dpad_angle(c, 5);

    // Auto-detect neGcon vs. DualShock
    // neGcon resting signature: rx == 0x00 and ry near 0xFF (> 0xE0)
    if (rx == 0x00 && ry > 0xE0 && lx > 0x60 && lx < 0xA0)
    {
        is_ds_mode = 0;
    }
    // DualShock mode: rx near center (0x40..0xC0) or DS-only buttons pressed
    else if ((rx > 0x40 && rx < 0xC0) ||
             bit(c->buffer + 5, 6) || bit(c->buffer + 5, 7) || // Cross, Square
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

        // Twist (lx) -> Left Stick X
        c->controlData.leftX = (lx > (0x80 - P2TOP3_TWIST_DEADZONE) &&
                                lx < (0x80 + P2TOP3_TWIST_DEADZONE)) ? 0x80 : lx;
        c->controlData.leftY = 0x80;

        // Combined Analog I (ly < 0x80) -> R2 & Analog II (ly > 0x80) -> L2
        if (ly < (0x80 - P2TOP3_ANALOG_DEADZONE))
        {
            uint16_t scaled_rt = (uint16_t)(0x80 - ly) * 2;
            c->controlData.rt = (scaled_rt > 0xFF) ? 0xFF : (uint8_t)scaled_rt;
            if (c->controlData.rt > P2TOP3_TRIGGER_THRESHOLD)
                c->controlData.buttons |= SCE_CTRL_RTRIGGER;
        }
        else if (ly > (0x80 + P2TOP3_ANALOG_DEADZONE))
        {
            uint16_t scaled_lt = (uint16_t)(ly - 0x80) * 2;
            c->controlData.lt = (scaled_lt > 0xFF) ? 0xFF : (uint8_t)scaled_lt;
            if (c->controlData.lt > P2TOP3_TRIGGER_THRESHOLD)
                c->controlData.buttons |= SCE_CTRL_LTRIGGER;
        }

        // Inverted Analog L Shoulder (ry: 0xFF -> 0x00) -> L1 + Right Stick Y-
        uint8_t l_val = 0xFF - ry;
        c->controlData.rightX = 0x80;
        c->controlData.rightY = (uint8_t)(0x80 - (l_val / 2));
        if (l_val > P2TOP3_L1_THRESHOLD)
            c->controlData.buttons |= SCE_CTRL_L1;

        // PS/Home combo: R + Start + D-Pad Up
        if (bit(c->buffer + 6, 3) && bit(c->buffer + 6, 5) && (c->controlData.buttons & SCE_CTRL_UP))
        {
            c->controlData.buttons |= SCE_CTRL_PSBUTTON;
            c->controlData.buttons &= ~(SCE_CTRL_START | SCE_CTRL_UP);
        }
    }
    else
    {
        // --- Standard PS1 Digital / DualShock 1 / DualShock 2 ---
        if (bit(c->buffer + 5, 6))
            c->controlData.buttons |= SCE_CTRL_CROSS;
        if (bit(c->buffer + 5, 5))
            c->controlData.buttons |= SCE_CTRL_CIRCLE;
        if (bit(c->buffer + 5, 4))
            c->controlData.buttons |= SCE_CTRL_TRIANGLE;
        if (bit(c->buffer + 5, 7))
            c->controlData.buttons |= SCE_CTRL_SQUARE;

        if (bit(c->buffer + 6, 2))
            c->controlData.buttons |= SCE_CTRL_L1;
        if (bit(c->buffer + 6, 3))
            c->controlData.buttons |= SCE_CTRL_R1;
        if (bit(c->buffer + 6, 6))
            c->controlData.buttons |= SCE_CTRL_L3;
        if (bit(c->buffer + 6, 7))
            c->controlData.buttons |= SCE_CTRL_R3;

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

        if (bit(c->buffer + 6, 5))
            c->controlData.buttons |= SCE_CTRL_START;
        if (bit(c->buffer + 6, 4))
            c->controlData.buttons |= SCE_CTRL_SELECT;

        // PS/Home combo: L1 + R1 + Start
        if (bit(c->buffer + 6, 2) && bit(c->buffer + 6, 3) && bit(c->buffer + 6, 5))
        {
            c->controlData.buttons |= SCE_CTRL_PSBUTTON;
            c->controlData.buttons &= ~SCE_CTRL_START;
        }

        // Digital mode (PS1 Digital Pad or DualShock Analog LED off)
        if ((rx == 0x7f || rx == 0x80) && (ry == 0x7f || ry == 0x80))
        {
            if (lx == 0x00)
                c->controlData.buttons |= SCE_CTRL_LEFT;
            else if (lx == 0xFF)
                c->controlData.buttons |= SCE_CTRL_RIGHT;

            if (ly == 0x00)
                c->controlData.buttons |= SCE_CTRL_UP;
            else if (ly == 0xFF)
                c->controlData.buttons |= SCE_CTRL_DOWN;

            c->controlData.leftX  = 0x80;
            c->controlData.leftY  = 0x80;
            c->controlData.rightX = 0x80;
            c->controlData.rightY = 0x80;
        }
        else
        {
            c->controlData.leftX  = lx;
            c->controlData.leftY  = ly;
            c->controlData.rightX = rx;
            c->controlData.rightY = ry;
        }
    }

    return 1;
}

#endif