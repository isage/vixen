#ifndef __DINPUT_SUPERSMARTJOY_H__
#define __DINPUT_SUPERSMARTJOY_H__
#include <psp2kern/ctrl.h>

// Super Smartjoy 2 (Smartjoy Family) SNES -> USB adapter
// VID 0x6666  PID 0x0667
//
// 3-byte input report (no report id):
//   buffer[0]: 8 button bits
//              bit0 = X(top)  bit1 = A(right)  bit2 = B(bottom)  bit3 = Y(left)
//              bit4 = Select  bit5 = Start     bit6 = L          bit7 = R
//   buffer[1]: X axis  (0x00 = Left, 0x80 = center, 0xFF = Right) - digital d-pad
//   buffer[2]: Y axis  (0x00 = Up,   0x80 = center, 0xFF = Down)  - digital d-pad
//
// SNES face buttons are mapped positionally onto the PlayStation diamond:
//   X (top) -> Triangle, A (right) -> Circle, B (bottom) -> Cross, Y (left) -> Square

#define SUPERSMARTJOY_AXIS_LOW  0x40
#define SUPERSMARTJOY_AXIS_HIGH 0xC0

uint8_t supersmartjoy_processReport(Controller *c, size_t length)
{
    if (length < 3)
        return 1;

    const uint8_t x = c->buffer[1];
    const uint8_t y = c->buffer[2];

    // D-Pad from the digital X/Y axes
    if (x < SUPERSMARTJOY_AXIS_LOW)
        c->controlData.buttons |= SCE_CTRL_LEFT;
    else if (x > SUPERSMARTJOY_AXIS_HIGH)
        c->controlData.buttons |= SCE_CTRL_RIGHT;

    if (y < SUPERSMARTJOY_AXIS_LOW)
        c->controlData.buttons |= SCE_CTRL_UP;
    else if (y > SUPERSMARTJOY_AXIS_HIGH)
        c->controlData.buttons |= SCE_CTRL_DOWN;

    // Face buttons (positional SNES -> PlayStation)
    if (bit(c->buffer, 0)) // SNES X (top)
        c->controlData.buttons |= SCE_CTRL_TRIANGLE;
    if (bit(c->buffer, 1)) // SNES A (right)
        c->controlData.buttons |= SCE_CTRL_CIRCLE;
    if (bit(c->buffer, 2)) // SNES B (bottom)
        c->controlData.buttons |= SCE_CTRL_CROSS;
    if (bit(c->buffer, 3)) // SNES Y (left)
        c->controlData.buttons |= SCE_CTRL_SQUARE;

    // Shoulders
    if (bit(c->buffer, 6)) // L
        c->controlData.buttons |= SCE_CTRL_L1;
    if (bit(c->buffer, 7)) // R
        c->controlData.buttons |= SCE_CTRL_R1;

    // Select / Start
    if (bit(c->buffer, 4))
        c->controlData.buttons |= SCE_CTRL_SELECT;
    if (bit(c->buffer, 5))
        c->controlData.buttons |= SCE_CTRL_START;

    // L + R + Start -> PS button (ViXEn convention, replaces home)
    if (bit(c->buffer, 6) && bit(c->buffer, 7) && bit(c->buffer, 5))
    {
        c->controlData.buttons |= SCE_CTRL_PSBUTTON;
        c->controlData.buttons &= ~SCE_CTRL_START;
    }

    // No analog sticks or analog triggers on this pad; keep neutral
    c->controlData.leftX  = 0x80;
    c->controlData.leftY  = 0x80;
    c->controlData.rightX = 0x80;
    c->controlData.rightY = 0x80;
    c->controlData.lt     = 0;
    c->controlData.rt     = 0;

    return 1;
}

#endif
