// SPDX-License-Identifier: GPL-3.0-or-later

// The panel link: the messages between ikernel and the program that shows the screen.
// The protocol is iDroid's and is documented in iDroid's kernel/hostlink.h. Apfelkern adds one
// message to it, 'IDPR', for the mouse of a desktop.
//
// A TCP socket on the loopback interface (default port 27042). All values little-endian.
// Server (ikernel) to client, 16-byte headers:
//   'IDFB' width height sequence, then width * height * 4 bytes of RGBA
//   'IDPW' on refresh-rate 0
//   'IDSR' sensor interval 0
// Client to server, 20 bytes each:
//   'IDTC' finger phase(0 down, 1 move, 2 up, 3 cancel) f32 x, f32 y (0..1, origin top left)
//   'IDKY' HID usage page, usage, down, 0
//   'IDCR' f32 distance, then zeros
//   'IDPR' f32 x, f32 y (0..1, origin top left), buttons down (1 left, 2 right, 4 middle), 0
//
// Plain C, so the shell and the kernel both include it.
#pragma once
#include <stdint.h>

enum {
  kPanelDefaultPort = 27042,
  kPanelFrame = 0x42464449,   // 'IDFB'
  kPanelPower = 0x57504449,   // 'IDPW'
  kPanelSensor = 0x52534449,  // 'IDSR'
  kPanelTouch = 0x43544449,   // 'IDTC'
  kPanelKey = 0x594B4449,     // 'IDKY'
  kPanelWheel = 0x52434449,   // 'IDCR'
  kPanelPointer = 0x52504449, // 'IDPR'
  kPanelMotion = 0x4D444449,  // 'IDDM' (48 bytes, client to server)
};

enum { kPanelServerHeader = 16, kPanelClientMessage = 20, kPanelMotionMessage = 48 };
enum { kTouchDown = 0, kTouchMove = 1, kTouchUp = 2, kTouchCancel = 3 };
enum { kPointerLeft = 1, kPointerRight = 2, kPointerMiddle = 4 };
