#pragma once
#include <WebServer.h>
#include <sys/socket.h>

// WebServer in the pinned ESP32 Arduino core holds the only request slot
// for up to 5 s after accept, even when a browser just preconnects.
// Keep idle sockets separate until there are bytes for the standard parser.
class BoilerServer : public WebServer {
  struct Pending {
    WiFiClient client;
    unsigned long since = 0;
  };
  Pending queue[4];

public:
  BoilerServer() : WebServer(80) {}
  void poll() {
    if (_currentStatus != HC_NONE) {
      handleClient();
      return;
    }
    const unsigned long now = millis();
    bool accepted = false;
    for (auto &slot : queue) {
      if (slot.client.fd() < 0 && !accepted) {
        slot.client = _server.available();
        accepted = true;
        slot.since = now;
      }
      if (slot.client.fd() < 0)
        continue;
      // A one-byte peek distinguishes an idle socket from a closed peer
      // without consuming any part of the request.
      char byte;
      int ready = recv(slot.client.fd(), &byte, 1, MSG_PEEK | MSG_DONTWAIT);
      if (ready <= 0) {
        if (ready == 0 || (errno != EWOULDBLOCK && errno != EAGAIN) ||
            now - slot.since >= HTTP_MAX_DATA_WAIT)
          slot.client.stop();
        continue;
      }
      _currentClient = slot.client;
      slot.client = WiFiClient();

      _currentStatus = HC_WAIT_READ;
      _statusChange = now;
      // WiFiClient::connected() in this core inspects errno on zero-byte reads.
      errno = 0;
      handleClient();
      return;
    }
  }
};
