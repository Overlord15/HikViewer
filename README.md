# HikViewer – Hikvision DVR live viewer (Qt 6 / C++)

Enter the DVR IP, camera count, username and password – RTSP URLs are built automatically:

    rtsp://user:pass@IP:554/Streaming/Channels/<cam><01|02>
    Camera 1  -> 101 (main HD)  / 102 (sub)
    Camera 2  -> 201 / 202 ...  Camera 10 -> 1001 / 1002

## Features
- Camera count in multiples of 4 (2x2, 4x2, 4x4, 5x4, 6x4, 8x4 layouts), strict 16:9 cells, centered
- All video is stretched to 16:9 (fixes squeezed/anamorphic Hikvision sub-streams)
- Switch Sub (x02) / Main HD (x01) live
- Drag a tile onto another to swap positions (order remembered per camera count)
- Double-click a tile to enlarge / restore; F11 / Esc for fullscreen
- Auto-reconnect every 4 s if a stream drops
- Special characters in passwords are URL-encoded automatically

## Build (Qt 6.5+ recommended – FFmpeg backend)
    mkdir build && cd build
    cmake .. -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/gcc_64     # or msvc2019_64 / mingw
    cmake --build . --config Release
Linux (Ubuntu 24.04): `sudo apt install cmake qt6-base-dev qt6-multimedia-dev`
Or just open CMakeLists.txt in Qt Creator.

## DVR-side tips
- RTSP port is 554 by default (Configuration > Network > Advanced > Port).
- Newer firmware: enable "RTSP Authentication = digest/basic" compatible mode, and use a user with Remote Live View rights.
- 16 main-stream 1080p/4K feeds are heavy for software decoding; use Sub stream for the grid, double-click a tile for detail.
- The password is not saved to disk.
