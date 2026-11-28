Composer
========

Composer is a song editor for creating (and converting) notes for music games in various formats. It attempts to make the process easy by automating as much as possible while providing a simple and attractive interface to do the remaining manual work.

Homepage: http://performous.org/composer

![Composer](docs/screenshot.png)

Features
--------

* Song pitch analysis based on the esteemed algorithms from Performous: the sung pitch is drawn on top of the notes, and untimed notes snap to it automatically.
* Fast workflow: drop a music file and lyrics, press Space and tap N at each phrase, then fine tune with the mouse and keyboard.
* Zoomable interface with a time ruler and a song overview in the scroll bar, to quickly get an overview or do very precise timing.
* Possibility to synthesize the notes to get a feel of their "sound".
* Dark theme (View &rarr; Dark theme to use the system look), recent files, drag and drop of music, video and song files.
* Import/export in various formats including:
	- SingStar XML
	- UltraStar TXT
	- Frets on Fire MIDI
	- LRC, Enhanced LRC and Soramimi (timing only)
	- Plain text lyrics

Opening a song also loads the music and video it refers to. See [docs/FileFormats.txt](docs/FileFormats.txt) for the details of each format.

Keyboard and mouse
------------------

| Key / mouse | Action |
|---|---|
| Space (in the note area) / P | Play / pause |
| N / M | Time the current phrase / skip to the next phrase |
| Left / Right | Select the previous / next note |
| Up / Down | Move the selected notes one semitone |
| Enter, double click | Edit the lyric |
| Home / End | Song start / last note |
| Mouse wheel, Ctrl+- / Ctrl++ / Ctrl+0 | Zoom |
| Shift+wheel | Scroll in time |
| Middle click a note | Split it |
| Right click | Context menu with every note action |

Latest builds
==========
- [Linux - Ubuntu 22.04](https://nightly.link/performous/composer/workflows/build_and_release/master/Composer-latest-ubuntu_22.04.deb.zip)
- [Linux - Ubuntu 24.04](https://nightly.link/performous/composer/workflows/build_and_release/master/Composer-latest-ubuntu_24.04.deb.zip)
- [Linux - Debian 12](https://nightly.link/performous/composer/workflows/build_and_release/master/Composer-latest-debian_12.deb.zip)
- [Linux - Fedora 36](https://nightly.link/performous/composer/workflows/build_and_release/master/Composer-latest-fedora_36.rpm.zip)
- [Linux - Fedora 37](https://nightly.link/performous/composer/workflows/build_and_release/master/Composer-latest-fedora_37.rpm.zip)
- [Linux - Fedora 38](https://nightly.link/performous/composer/workflows/build_and_release/master/Composer-latest-fedora_38.rpm.zip)
- [Linux - Fedora 39](https://nightly.link/performous/composer/workflows/build_and_release/master/Composer-latest-fedora_39.rpm.zip)
- [Linux - Fedora 40](https://nightly.link/performous/composer/workflows/build_and_release/master/Composer-latest-fedora_40.rpm.zip)
- [Linux - Fedora 41](https://nightly.link/performous/composer/workflows/build_and_release/master/Composer-latest-fedora_41.rpm.zip)
- [Linux - AppImage](https://nightly.link/performous/composer/workflows/build_and_release/master/Composer-latest.AppImage.zip)

Build & Install
--------

For building the master branch you will need:

* CMake 3.16 or newer and a C++17 compiler
* Qt 6.2 or newer: Core, Gui, Widgets, Xml and Multimedia (plus the platform and multimedia plugins at runtime)

FFmpeg/Libav:
LibAVCodec, LibAVUtil, LibAVFormat, LibSWResample

Other:
Zlib, Xvid, ssleay, libxml, libx264, libvorbis, libtheora, libspeex, libpng, libstdc++, libpcre,
libopus, libopencore, libogg, libnettle, libmp3lame, liblzma, libintl, libiconv, libhogweed, libharfbuzz, libgnutls, libgmp, glib, libgcc, libfreetype, libeay32, libbz2, libbluray, icuuc, icuin, icudt.

Build for linux:
To build for linux simply install the required libraries through your distribution's package manager along with CMake, for example on Debian/Ubuntu:

    sudo apt install cmake build-essential qt6-base-dev qt6-multimedia-dev libgl-dev \
        libavcodec-dev libavformat-dev libswresample-dev

Then configure, build, run the tests and install:

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build -j
    (cd build && ctest --output-on-failure)
    sudo cmake --install build

Build for Windows:
To build for Windows simply install the required libraries through vcpkg. Then startup Visual Studio and let cmake generate your makefiles. Then build the project and make it run.
