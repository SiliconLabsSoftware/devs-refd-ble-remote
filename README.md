# Bluetooth remote control  
This reference design is for implementing a wireless Bluetooth Low Energy (BLE) remote control system. It demonstrates a complete solution with a bootloader for firmware updates, a transmitter application for command transmission, and a (test) receiver for processing the remote control commands.  

The demo contains the following projects:
 - [Transmitter bootloader](projects/transmitter_btl/readme.md)  
    The transmitter bootloader enables over-the-air (OTA) firmware updates, ensuring the remote control stays up-to-date.  
 - [Transmitter application](projects/transmitter_app/readme.md)  
    The remote firmware supports BLE and infrared transmission, motion sensing,
    voice streaming over BLE, up to 48 buttons, a backlight, and an activity LED.
    BRD9408 adds a gyroscope, microphone-triggered wake, local keyword spotting,
    and buzzer feedback.
 - [Receiver](projects/receiver/readme.md)  
   Test application to verify the correctness of the transmitter application and bootloader.  
 - [Receiver on Host](projects/receiver_on_host/README.md)  
   Desktop tool (Python-based) that acts as a BLE receiver on Windows, macOS, or Linux. Features include:
   - BLE scanning and connection using Bleak
   - ADPCM audio reception, decoding, and WAV file writing
   - Key press and battery status display
   - Optional IR capture using Flirc tools
   - Optional AI analysis using Gemini API
   - Optional IMU pointer demo
   - Cross-platform Tkinter-based UI  

## Hardware
### Transmitter
Use one of these remote boards.  
Select the matching `HW_VERSION` when building both the transmitter application and its bootloader.
- **BRD9402, BLE remote:**  
  EFR32BG22 (`EFR32BG22C224F512IM40`) with a PDM microphone.  
  Use `REMOTE_V1` for board revision v0.1 or `REMOTE_V2` for v0.2.
- **BRD9408, advanced BLE remote:**  
  EFR32MG24 (`EFR32MG24B210F1536IM48`) with an LSM6DSM IMU and a T5848 I2S microphone.  
  Use `REMOTE_ADVANCED_V1` (the default).

Use a Wireless Starter Kit (WSTK, BRD4001 or BRD4002) to program and debug the transmitter.  
Connect BRD9402 to the WSTK through its Mini Simplicity connector and set the board's power switch to `DBVDD` for debugging.
`BVDD` power switch position is for normal (battery) operation.  
See the [transmitter pin mapping](projects/transmitter_app/readme.md#pin-mapping).

### Receiver
- **Embedded test receiver:**  
  Mount the BRD4187C radio board on a WSTK and plug the custom receiver expansion board directly into the WSTK expansion header.  
  If you don't have the expansion board, follow the [receiver wiring examples](projects/receiver/readme.md#example-connections-with-suggested-components-without-expansion-board) for IR and audio.  
  Use a second WSTK if you also need to program or debug the transmitter at the same time.
- **Desktop BLE receiver:**  
  Use [Receiver on Host](projects/receiver_on_host/README.md) on a computer with Bluetooth LE.  
  It doesn't require a BRD4187C, a receiver expansion board, or a WSTK for the receiver.

## Build
The makefiles use only GNU make built-ins, `cmake -E ...` and [`projects/make_utils.py`](projects/make_utils.py) as their "shell", so the build runs natively on Linux, macOS and Windows (`cmd.exe` / PowerShell) without Git Bash, MSYS or WSL. If you don't want to manage the toolchain locally, jump to [Build with Docker](#build-with-docker) -- the provided [Dockerfile](Dockerfile) sets up everything below for you.

### Build system dependencies
Put **GNU `make`** and **CMake 3.27 or later** on `PATH` for firmware builds.
Install them with your OS package manager, or use `slt install make` and `slt install cmake` and add their executable directories to `PATH`.

Project generation and CMake look up the SDK, extension, Arm GCC, Ninja, and Commander through `slt where ...`.  
Set `SLT_EXE` to override the `slt` executable found on `PATH`.  
SLC is also discovered through SLT, with a fallback to `PATH`.  
Keep Python on `PATH` or set `PY_CMD`.  
If you don't use SLT, set the paths explicitly.

| Tool | Install | Override env var |
|---|---|---|
| `slc-cli` (`slc` / `slc.bat`) -- per-project regeneration ([`projects/sisdk_project_generate_make.mak`](projects/sisdk_project_generate_make.mak)) | `slt install slc-cli` | `SLC` |
| Simplicity SDK -- pinned in [`sisdk.version`](sisdk.version) | `slt install simplicity-sdk/<version>` | `SISDK_PATH` |
| AIML extension -- required by `transmitter_app`, pinned in [`aiml.version`](aiml.version) | `slt install aiml/<version>` | `AIML_PATH` |
| `gcc-arm-none-eabi` -- embedded compile toolchain | bundled by `slt` (transitive) | `ARM_GCC_DIR` |
| `ninja` -- `Ninja Multi-Config` cmake generator backend | bundled by `slt` (transitive) | `NINJA_EXE_PATH` |
| Simplicity Commander -- post-build conversion step | `slt install commander` | `POST_BUILD_EXE` |
| Python 3 -- runs [`projects/make_utils.py`](projects/make_utils.py) and the optional `receiver_on_host` tool | bundled by `slt` (transitive) | `PY_CMD` (defaults to `python` on Windows, `python3` elsewhere) |

The [Makefile](Makefile) and [Dockerfile](Dockerfile) read the version pins above.  
Project generation applies those versions to the SLC project metadata.  
See <https://www.silabs.com/software-and-tools/simplicity-studio/silicon-labs-tool> for the `slt` installer.

### Build types
The firmware projects support `debug` and `release` builds.  
The default is `debug`, which defines `DEBUG=1` for development. `release` leaves `DEBUG` undefined.

### Build with Make
To build every binary you shall run (in the root folder)
```shell
make
```

The following build targets are available:
 - `all`  
    Builds all three firmware projects. This is the default.
 - `transmitter_btl`  
    Will build bootloader/apploader for the transmitter application.  
 - `transmitter_app`  
    Will build BLE remote transmitter application.  
 - `receiver`  
    Will build the test receiver of the BLE remote.  
 - `receiver_on_host`  
    Creates the Python virtual environment and starts the desktop receiver.
 - `generate`  
    Run only the `slc generate` step for every component (no compilation).  
 - `documentation`  
    Generate the Doxygen HTML documentation and, when enabled, the PDF.

The following arguments can be also added:
 - `TARGET`  
  What shall be the selected project target. Can be: `clean_build`, `configure_build`, `clean`, `configure` or `build`.  
  The `build` can be used for incremental building of a project but `configure` step must be at least once executed before this.  
  The `clean_build` will execute clean, configure and build in this order.  
  The `configure_build` will execute configure and build in this order this is the default selection.
- `TYPE`  
   What shall be the selected project build type. Can be: `debug`, or `release`.
- `HW_VERSION`  
  Transmitter hardware selector. Use `REMOTE_V1`, `REMOTE_V2`, or `REMOTE_ADVANCED_V1` as listed under [Transmitter](#transmitter).  
  It selects both the MCU part in the [Makefile](Makefile) and the pin mapping in [`sl_transmitter_hw_config.h`](projects/common/src/sl_transmitter_hw_config.h).
- `TRANSMITTER_MCU`  
  Optional MCU part override for `transmitter_app` and `transmitter_btl`.  
  It changes the part used for SLC generation but does not change the `HW_VERSION` pin mapping.  
  Use `HW_VERSION` to select a remote board.

For example, build the matching bootloader and application for BRD9408:
```shell
make transmitter_btl transmitter_app HW_VERSION=REMOTE_ADVANCED_V1 TYPE=release TARGET=clean_build
```

For BRD9402, replace `REMOTE_ADVANCED_V1` with `REMOTE_V1` (v0.1) or `REMOTE_V2` (v0.2).
`TARGET=clean_build` discards previous CMake output when switching hardware.

#### Project generation step (`slc generate`)
For `transmitter_app`, `transmitter_btl`, and `receiver` the build system runs `slc generate` automatically before cmake -- there is no need to invoke it by hand.
For the transmitter projects the resolved `TRANSMITTER_MCU` is passed as `slc generate --with <mcu>`.
For `receiver` the part (`EFR32MG24B220F1536IM48`) and board (`brd4187c`) are pinned in [`projects/receiver/receiver.slcp`](projects/receiver/receiver.slcp), so no `--with` argument is needed.

Additional clean targets:
 - `clean`  
   Removes the CMake build directories without removing generated project files or the generation stamps.
 - `distclean`  
   Runs `clean` and also removes SLC-generated files, including SDK and AIML copies, and the `.slc_generated_*.stamp` files.  
   The next `make` regenerates those files.

### Generate documentation
The documentation target builds the public C and Python API documentation from
the production projects:

```shell
make documentation
```

Use `BUILD_PDF=NO` when only the HTML output is needed:

```shell
make documentation BUILD_PDF=NO
```

The generated HTML is written to `documentation/html/`.  
The PDF is written to `documentation/BleRemoteDoc.pdf` when PDF generation is enabled.  
Doxygen and TeX Live are included in the Docker image when it is built with `--build-arg INSTALL_DOXYGEN=YES`.

### Build with Docker
Install [Docker](https://docs.docker.com/engine/install/), then run from the
repository root:

```shell
make docker_image
make docker_build
```

The firmware build image targets x86-64 Linux, including on Apple Silicon, because the Dockerfile installs the Linux x86-64 SLT package.

On Linux or macOS you can also run Docker directly:
```shell
docker build --platform linux/amd64 --build-arg ARCH=x86_64 -t build-env:latest .
docker run --rm --platform linux/amd64 -v "$PWD:/home/ble-remote" \
  -w /home/ble-remote build-env:latest make all
```

## Flashing
Can be flashed on any host with Simplicity Commander (or with any compatible ARM debugger).
Simplicity Commander guide: https://www.silabs.com/documents/public/user-guides/ug162-simplicity-commander-reference-guide.pdf

## Debug
[Ozone](https://www.segger.com/products/development-tools/ozone-j-link-debugger/) is the suggested debugger.  
User guide can be found here: https://www.segger.com/downloads/jlink/UM08025_Ozone.pdf

## Testing and Development Tools
The remote has one dedicated "Voice/Mic" button.  
Pressing it starts audio capture from the board-specific microphone and sends the audio over BLE to a connected receiver.

### Receiver on Host
The [Receiver on Host](projects/receiver_on_host/README.md) is a Python desktop application for testing the BLE remote on Windows, macOS, or Linux without a separate embedded receiver.  
See the [setup instructions](projects/receiver_on_host/README.md#setup) for prerequisites and configuration.

### BLE Voice Testing with Simplicity SDK
Alternatively, the BLE voice transmission can be verified with a PC application which is present in the Simplicity SDK.  
The project name is "BT Host Voice", default location (Simplicity SDK relative path): `app/bluetooth/example_host/bt_host_voice/`.  
A How-To can be found in the voice SoC application example: `app/bluetooth/example/bt_soc_voice/readme.md`.  

Note that the MAC address of the remote transmitter shall be provided to the PC application, otherwise it won't be able to connect to the remote transmitter.  
If encoding is enabled then `SYS_CNF_VOICE_ENCODE_SEND_STATE` shall be 0 because the PC application does not support the encoding state (only the remote receiver but for that this macro shall be 1). If encoding is disabled (add `-e` flag) then `SYS_CNF_VOICE_ENCODE_SEND_STATE` can be 0 or 1, it does not matter.

Example commands:
```shell
  ./exe/bt_host_voice -u /dev/tty.usbmodem0004402543721 -a 34:25:B4:10:AE:A9 -s 16000 -o brd9402_test_audio
  cd scripts/raspbian ; sh convert.sh ; cd ../..
```
The current path in the example is `<SDK_PATH>/app/bluetooth/example_host/bt_host_voice/`.  
The convert.sh script will search for the audio data on the Desktop by default so you need to copy the audio file there or modify the script to search in the current directory.

## Libraries
- Simplicity SDK -- version pinned in [sisdk.version](sisdk.version)

## License
 - See the [LICENSE.md](./LICENSE.md) file for details.
 - If ST accelerometer is used (LIS2Dx12), [this BSD 3 license of ST](./projects/transmitter_app/drivers/accelerometer/lis2dx12/LICENSE.txt) must also apply.
 - The STMicroelectronics LSM6DSM IMU register driver is covered by the [BSD 3-Clause License](./projects/transmitter_app/drivers/imu/lsm6dsm/LICENSE.txt).
