This project has been trimmed to use only the WebSocket version.

What changed:
- Removed legacy HTTP-only sources under `src/` and `include/`.
- Kept `websocket_version/` as the sole source of truth.
- PlatformIO now builds only `websocket_version/src` with include path `websocket_version/include`.

How to build:
- Build/Upload the default environment `pico_arduino_websocket` from PlatformIO.
