#pragma once
#include <stdint.h>
// One mailbox, shared by the USB reader and the Full-access HTTP handler.
enum class TxState {
  Idle,
  Pending,
  Expired,
  Unavailable,
  Busy,
  Fault,
  Waiting,
  Timeout,
  Reply
};
void requestRadioTest(uint32_t now, uint8_t action);
TxState radioResult();
bool refreshAvailable();
unsigned replyMillis();
