// SPDX-License-Identifier: MIT
#include "dekatron_client.h"

namespace dekc {

namespace {
dek::Status g_last;
ctl::Client g_client(dek::I2C_ADDRESS, dek::PROTOCOL_VERSION, dek::MODULE_ID, sizeof(dek::Status), &g_last);
} // namespace

ctl::Client &client() { return g_client; }
void poll() { g_client.poll(); }
void setPolling(bool on) { g_client.setPolling(on); }
bool polling() { return g_client.polling(); }

bool readStatus(dek::Status *s)
{
    if (!g_client.read()) {
        return false;
    }
    *s = g_last;
    return true;
}

bool lastStatus(dek::Status *s)
{
    if (g_client.have()) {
        *s = g_last;
    }
    return g_client.have();
}

int command(uint8_t op, const uint8_t *payload, uint8_t len) { return g_client.command(op, payload, len); }
int raw(const uint8_t *frame, uint8_t n) { return g_client.raw(frame, n); }
Stats stats() { return g_client.stats(); }

} // namespace dekc
