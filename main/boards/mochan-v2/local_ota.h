#pragma once

// Local web OTA upload, toggled by long-pressing BOOT (2s):
// - starts an HTTP upload page on port 80 and shows a fullscreen
//   "OTA升级 http://<ip>/" prompt
// - long-press again to exit; auto-closes after 5 minutes idle
// - uploaded app firmware is written to the inactive OTA partition,
//   verified, then the device reboots into it
void ToggleLocalOta();
