#pragma once

// Connection decisions for the FTDI DMX interface, kept separate from the
// hardware driver so the rules can be unit-tested.
namespace ConnectionPolicy
{
    // EnveLight only opens an interface when exactly one FTDI device is present.
    inline bool canOpenInterface (int deviceCount) noexcept
    {
        return deviceCount == 1;
    }

    // The 1 Hz timer keeps polling and attempts an automatic (re)connect only
    // while auto-reconnect is armed and exactly one interface is present.
    inline bool shouldAutoConnect (bool autoReconnect, int deviceCount) noexcept
    {
        return autoReconnect && canOpenInterface (deviceCount);
    }
}
