#ifndef __DINPUT_RAPHNETPSX_H__
#define __DINPUT_RAPHNETPSX_H__

#include <psp2kern/ctrl.h>

// Raphnet PS1/PS2 controller to USB adapter (VID: 0x289b, PID: 0x0044)
#define RAPHNET_AXIS_MIN          0
#define RAPHNET_AXIS_MAX          31875
#define RAPHNET_STICK_DEADZONE    6

#define NEGCON_BTN_REST           16400
#define NEGCON_BTN_SPAN           15410
#define NEGCON_TWIST_DEADZONE     8
#define NEGCON_TRIGGER_THRESHOLD  10
#define NEGCON_L1_THRESHOLD       20

// Mode auto-detection thresholds
#define NEGCON_L_DETECT_THRESH    16300
#define DS_AY_LOW_THRESH          14500
#define DS_AY_HIGH_THRESH         17500
#define DS_RAXIS_LOW_THRESH       13000

static inline uint16_t raphnet_u16_le(const uint8_t *p)
{
  return (uint16_t)(*p) | ((uint16_t)(*(p + 1)) << 8);
}

static inline uint8_t negcon_scale_half_axis(uint16_t raw)
{
  int32_t val = (int32_t)raw - NEGCON_BTN_REST;
  if (val <= 0)
    return 0;
  if (val >= NEGCON_BTN_SPAN)
    return 255;
  return (uint8_t)((val * 255) / NEGCON_BTN_SPAN);
}

static inline uint8_t raphnet_scale_axis(uint16_t raw, uint8_t deadzone)
{
  int32_t v = (int32_t)raw;
  if (v < RAPHNET_AXIS_MIN)
    v = RAPHNET_AXIS_MIN;
  if (v > RAPHNET_AXIS_MAX)
    v = RAPHNET_AXIS_MAX;

  uint8_t scaled = (uint8_t)((v * 254) / RAPHNET_AXIS_MAX);
  if (scaled > (127 - deadzone) && scaled < (127 + deadzone))
    scaled = 127;
  return scaled;
}

uint8_t raphnetpsx_processReport(Controller *c, size_t length)
{
  static int last_device_id = -1;
  static uint8_t is_ds_mode = 0;

  if (length < 14)
    return 1;

  // Reset to neGcon default whenever the USB adapter is reconnected
  if (c->device_id != last_device_id)
  {
    last_device_id = c->device_id;
    is_ds_mode = 0;
  }

  // D-Pad (Byte 14 bits 4..7 - shared across all PSX controllers)
  if (bit(c->buffer + 14, 4))
    c->controlData.buttons |= SCE_CTRL_UP;
  if (bit(c->buffer + 14, 5))
    c->controlData.buttons |= SCE_CTRL_DOWN;
  if (bit(c->buffer + 14, 6))
    c->controlData.buttons |= SCE_CTRL_LEFT;
  if (bit(c->buffer + 14, 7))
    c->controlData.buttons |= SCE_CTRL_RIGHT;

  uint16_t raw_ax0 = raphnet_u16_le(c->buffer + 1);
  uint16_t raw_ax1 = raphnet_u16_le(c->buffer + 3);
  uint16_t raw_ax2 = raphnet_u16_le(c->buffer + 5);
  uint16_t raw_ax3 = raphnet_u16_le(c->buffer + 7);
  uint16_t raw_ax5 = raphnet_u16_le(c->buffer + 11);

  // Auto-detect neGcon vs. Standard PS1 / DualShock 1/2:
  // Axis 5 (bytes 11..12) is unused on DualShock, so pressing neGcon L cleanly
  // switches back to neGcon mode when hot-swapping without unplugging USB.
  if (raw_ax5 > NEGCON_L_DETECT_THRESH)
  {
    is_ds_mode = 0;
  }
  else if (raw_ax1 < DS_AY_LOW_THRESH || raw_ax1 > DS_AY_HIGH_THRESH ||
           raw_ax2 < DS_RAXIS_LOW_THRESH || raw_ax3 < DS_RAXIS_LOW_THRESH ||
           bit(c->buffer + 13, 0) || bit(c->buffer + 13, 1) ||
           bit(c->buffer + 13, 5) || bit(c->buffer + 13, 6) ||
           (*(c->buffer + 14) & 0x0F))
  {
    is_ds_mode = 1;
  }

  if (!is_ds_mode)
  {
    // --- Namco neGcon ---
    if (bit(c->buffer + 13, 2))
      c->controlData.buttons |= SCE_CTRL_CIRCLE;   // A
    if (bit(c->buffer + 13, 3))
      c->controlData.buttons |= SCE_CTRL_TRIANGLE; // B
    if (bit(c->buffer + 13, 4))
      c->controlData.buttons |= SCE_CTRL_START;    // Start
    if (bit(c->buffer + 13, 7))
      c->controlData.buttons |= SCE_CTRL_R1;       // R

    // Twist (bytes 1..2) -> Left Stick X
    c->controlData.leftX = raphnet_scale_axis(raw_ax0, NEGCON_TWIST_DEADZONE);
    c->controlData.leftY = 127;

    // Analog Button I (bytes 5..6) -> R2
    c->controlData.rt = negcon_scale_half_axis(raw_ax2);
    if (c->controlData.rt > NEGCON_TRIGGER_THRESHOLD)
      c->controlData.buttons |= SCE_CTRL_RTRIGGER;

    // Analog Button II (bytes 7..8) -> L2
    c->controlData.lt = negcon_scale_half_axis(raw_ax3);
    if (c->controlData.lt > NEGCON_TRIGGER_THRESHOLD)
      c->controlData.buttons |= SCE_CTRL_LTRIGGER;

    // Analog L Shoulder (bytes 11..12) -> L1 + Right Stick Y-
    uint8_t l_scaled = negcon_scale_half_axis(raw_ax5);
    c->controlData.rightX = 127;
    c->controlData.rightY = (uint8_t)(127 - (l_scaled / 2));
    if (l_scaled > NEGCON_L1_THRESHOLD)
      c->controlData.buttons |= SCE_CTRL_L1;

    // PS/Home combo: R + Start + D-Pad Up
    if (bit(c->buffer + 13, 7) && bit(c->buffer + 13, 4) && bit(c->buffer + 14, 4))
    {
      c->controlData.buttons |= SCE_CTRL_PSBUTTON;
      c->controlData.buttons &= ~(SCE_CTRL_START | SCE_CTRL_UP);
    }
  }
  else
  {
    // --- Standard PS1 Digital / DualShock 1 / DualShock 2 ---
    if (bit(c->buffer + 13, 0))
      c->controlData.buttons |= SCE_CTRL_SQUARE;
    if (bit(c->buffer + 13, 1))
      c->controlData.buttons |= SCE_CTRL_CROSS;
    if (bit(c->buffer + 13, 2))
      c->controlData.buttons |= SCE_CTRL_CIRCLE;
    if (bit(c->buffer + 13, 3))
      c->controlData.buttons |= SCE_CTRL_TRIANGLE;
    if (bit(c->buffer + 13, 4))
      c->controlData.buttons |= SCE_CTRL_START;
    if (bit(c->buffer + 13, 5))
      c->controlData.buttons |= SCE_CTRL_SELECT;
    if (bit(c->buffer + 13, 6))
      c->controlData.buttons |= SCE_CTRL_L1;
    if (bit(c->buffer + 13, 7))
      c->controlData.buttons |= SCE_CTRL_R1;

    if (bit(c->buffer + 14, 0))
    {
      c->controlData.buttons |= SCE_CTRL_LTRIGGER;
      c->controlData.lt = 255;
    }
    if (bit(c->buffer + 14, 1))
    {
      c->controlData.buttons |= SCE_CTRL_RTRIGGER;
      c->controlData.rt = 255;
    }
    if (bit(c->buffer + 14, 2))
      c->controlData.buttons |= SCE_CTRL_L3;
    if (bit(c->buffer + 14, 3))
      c->controlData.buttons |= SCE_CTRL_R3;

    // Left & Right Analog Sticks
    c->controlData.leftX  = raphnet_scale_axis(raw_ax0, RAPHNET_STICK_DEADZONE);
    c->controlData.leftY  = raphnet_scale_axis(raw_ax1, RAPHNET_STICK_DEADZONE);
    c->controlData.rightX = raphnet_scale_axis(raw_ax2, RAPHNET_STICK_DEADZONE);
    c->controlData.rightY = raphnet_scale_axis(raw_ax3, RAPHNET_STICK_DEADZONE);

    // PS/Home combo: Select + Start
    if (bit(c->buffer + 13, 5) && bit(c->buffer + 13, 4))
    {
      c->controlData.buttons |= SCE_CTRL_PSBUTTON;
      c->controlData.buttons &= ~(SCE_CTRL_SELECT | SCE_CTRL_START);
    }
  }

  return 1;
}

#endif