
# BLE Receiver on Host tool
> Desktop tool to scan & connect to a BLE remote and acts as a receiver.  

### What it does
- **Scan & connect** to a BLE remote using Bleak.
- **Receive ADPCM audio**, **decode**, and **write WAV** files.
- **Display key presses** and **battery** information from GATT characteristics.
- **IR (optional):** capture scancodes using the vendor `irtools` CLI and display key presses.
- **AI (optional):** send the recorded WAV to a Gemini model for quick analysis.
- **Pointer (optional):** use BRD9408 IMU notifications as pointer input.
- **Wake word diagnostics:** configure the BRD9408 wake mode and view local `on`/`off` detection scores when voice control is enabled in the firmware.
- **Cross-platform UI:** Tkinter-based desktop UI.

## Requirements

### Operating Systems
- **Windows 10/11**
- **macOS 15.6+**
- **Linux**: Ubuntu LTS and Raspbian are supported (other distros may work with manual BlueZ setup).

### Python Version
- Python 3.11 or later

### System Dependencies
- **Windows:** Windows BLE APIs (built-in)
- **macOS:** CoreBluetooth (built-in)
- **Linux:** BlueZ stack (must be installed and running)
- **All platforms:** a Bluetooth LE adapter and Tkinter for the GUI

### Optional Features
- **IR capture:** Flirc software + IR USB receiver
- **AI analysis:** Gemini API key

## Project layout
```
projects/receiver_on_host/
|-- ai/                # AI client and integration (Gemini)
|-- audio/             # ADPCM decode, WAV writer, audio controller
|-- bt/                # BLE central abstraction and Bleak-based implementation
|-- ir/                # IR receiver abstraction and `irtools`-based implementation
|-- pointer/           # IMU pointer processing
|-- wakeword/          # Remote wake mode and keyword detection diagnostics
|-- ui/                # Tkinter UI and event bus
|-- app.py             # Application composition & orchestration
|-- main.py            # Entry point
|-- config.py/json     # Defaults + runtime configuration
`-- requirements.txt   # Python dependencies
```

## Setup
### Prerequisites
- Python 3.11+ installed (and on `PATH`). Verify with `python --version` on Windows
  or `python3 --version` on macOS and Linux.
- Flirc tool from [flirc.tv](https://flirc.tv/) is required only for optional
  IR capture. Set `irtool_path` in `config.json` if `irtools` is not on PATH.
- Run the manual setup commands below from `projects/receiver_on_host/`.

### Windows
#### Installation Steps
```batch
REM Create virtual environment
python -m venv venv

REM Activate virtual environment
venv\Scripts\activate

REM Upgrade pip and install dependencies
pip install --upgrade pip
pip install -r requirements.txt
```

#### Clean Install (Optional)
If you need to start fresh, remove existing venv:
```batch
rmdir /s /q venv
```

### Linux and macOS
If `python3 -m tkinter` fails, install the Tkinter package for your Python installation.  
For example, use `python3-tk` on Ubuntu or the matching `python-tk` formula for Homebrew Python on macOS.

#### Installation Steps
```bash
# Create virtual environment
python3 -m venv venv

# Activate virtual environment
source venv/bin/activate

# Upgrade pip and install dependencies
pip install --upgrade pip
pip install -r requirements.txt
```

#### Clean Install (Optional)
If you need to start fresh, remove existing venv:
```bash
rm -rf venv
```

## Optional Configuration

### AI Analysis (Gemini)
If you don't have a Gemini API key,
[create one](https://ai.google.dev/gemini-api/docs/api-key).

#### Option 1: Environment Variables
**Windows:**
```batch
set GEMINI_API_KEY=your-api-key-here
```

**macOS/Linux:**
```bash
export GEMINI_API_KEY="your-api-key-here"
```

#### Option 2: Configuration File
Edit `config.json`:
```json
{
  "ai_api_key": "your-api-key-here",
  "ai_model_name": "gemini-2.5-flash"
}
```

The application reads the model name from `ai_model_name`; it does not read a
`GEMINI_MODEL` environment variable.

### App Usage
From the repository root, `make receiver_on_host` creates the virtual
environment, installs dependencies, and starts the tool.

If you used the manual setup instead, run these commands from `projects/receiver_on_host/`:

**Windows:**
```batch
venv\Scripts\activate
python main.py
```

**macOS:**
```bash
source venv/bin/activate
python main.py
```

**Linux:**
```bash
source venv/bin/activate
python main.py
# BLE sometimes requires elevated privileges on Linux then run with this:
sudo -E env PATH=$PATH python main.py
```

### Application Workflow
1. **Scan** for BLE devices
2. **Connect** to your remote
3. **Record** audio with the remote
4. **Play** the recorded WAV file
5. **(Optional)** Click **Analyze** to send audio to Gemini AI

## Configuration
Runtime configuration lives in
**`projects/receiver_on_host/config.json`**.

| Key               | Example                  | Notes                                                            |
| ----------------- | ------------------------ | ---------------------------------------------------------------- |
| `logging_level`   | `INFO`                   | DEBUG/INFO/WARNING/ERROR                                         |
| `scan_timeout`    | `6.0`                    | Seconds to scan for BLE peripherals                              |
| `remote_adv_name` | `BLE Remote Transmitter` | Expected advertised name of the target peripheral                |
| `irtool_path`     | `irtools`                | Optional Flirc tool path                                         |
| `ai_api_key`      | ``                       | Optional. If empty, can be provided via `GEMINI_API_KEY` env var |
| `ai_model_name`   | `gemini-2.5-flash`       | Optional. Defaults to `gemini-2.5-flash`                         |
| `pointer_*`       | See `config.json`        | Pointer sensitivity, axis, deadband, stationary, and bias tuning |


## GATT characteristics
These are read/written by the host to configure and receive data from the remote:

| Name                     | UUID                                   |
| ------------------------ | -------------------------------------- |
| `AudioData`              | `00ce7a72-ec08-473d-943e-81ec27fdc5f2` |
| `SampleRate`             | `00ce7a72-ec08-473d-943e-81ec27fdc601` |
| `FilterEnable`           | `00ce7a72-ec08-473d-943e-81ec27fdc602` |
| `EncodingEnable`         | `00ce7a72-ec08-473d-943e-81ec27fdc603` |
| `TransferStatus`         | `00ce7a72-ec08-473d-943e-81ec27fdc604` |
| `AudioChannels`          | `00ce7a72-ec08-473d-943e-81ec27fdc605` |
| `KeyStatus`              | `faf57611-a4ab-463c-bea5-afe486466760` |
| `KeyConfig`              | `438395b9-c5da-43b5-b886-2911de6e9a93` |
| `Battery`                | `5ae3ff03-96e6-4ccf-a8c6-499a7cccfa7b` |
| `BatteryMeasurementTime` | `7e4f9ee9-5f89-4290-a9b4-3f6f28c30fab` |
| `VoiceRecord`            | `47c24ddf-e65d-4406-942b-186111e46c35` |
| `UseLeftMic`             | `4da595b4-ef2b-452f-87b8-26ec86f6a38a` |
| `MicPdmDelay`            | `cc882a6f-fd2c-4b4b-a2ab-4be46c79db2c` |
| `LedTx`                  | `08e58602-d9e1-425b-be87-5949e753a3a3` |
| `LedBacklight`           | `b10700cf-9f63-4db3-9d22-a767b9ec3831` |
| `ForceKey`               | `a788971a-0ef3-449e-a10b-e58f9f4eae72` |
| `Accelerometer`          | `9a964383-63e8-47bb-a32c-8590d1685ae4` |
| `AccelerometerThreshold` | `e8dc605b-6518-4cf7-a1d0-60f0e54f6e6a` |
| `ImuSensorData`           | `d21cb8e5-70f9-4773-a166-e69fb6e82707` |
| `ImuSensorConfig`         | `5400c0bc-8a8b-46f8-8eec-9181df2b6616` |
| `ImuSamplingStart`        | `1bc26062-0aa3-4f85-b4c0-6da2ea4fbc2f` |
| `ImuSamplingEnable`       | `b2b86898-831a-42f0-ae18-6b37d968de8a` |
| `VoiceAiDetection`       | `eca5128f-0d40-4be3-92fd-599c2b21f455` |
| `AudioWakeEnable`        | `2356c90c-9bd2-4cea-a0d2-ca509813e49d` |
| `VoiceAiEnable`          | `3746ff5f-f348-40a6-a032-00745714a0a6` |
| `VoiceAiStartStop`       | `54cfb6b5-973b-4cf4-ade9-06a26c10ec99` |
| `AudioWakeStartStop`     | `ef8cff2a-e10d-44cf-9884-fe6a03729d96` |

## SW architecture
The **App** layer coordinates BLE, audio, IR, Gemini analysis, the IMU pointer,
and wake word diagnostics.
A **UI** layer (Tkinter) binds user actions to domain handlers via a thread-safe **EventBus**.

### Core class diagram
```mermaid
classDiagram
    class App {
      +run()
      +scan()
      +connect(addr)
    }

    App --> BtApp
    App --> AudioApp
    App --> IrApp
    App --> AiApp
    App --> UiTkinter
    App --> EventBus

    class BtApp {
      +scan()
      +connect(addr)
      +disconnect()
    }
    class BtCentral {
      <<abstract>>
      +scan()
      +connect()
      +read()
      +write()
      +notify()
    }
    class BtCentralBleak {
      +scan()
      +connect()
      +read()
      +write()
      +notify()
    }

    class AudioApp {
      +play()
      +stop()
      +on_audio()
    }
    class Audio {
      +push_chunk()
      +stats()
    }
    class IMAAdpcmDecoder
    class WavWriter

    class IrApp {
      +start()
      +stop()
      state
    }
    class IrReceiver {
      <<abstract>>
      +start()
      +stop()
    }
    class IrReceiverFlircIrTool

    class AiApp {+analyze()}
    class AiClient {
      <<abstract>>
      +send_text()
      +send_file()
    }
    class GeminiClient

    class UiTkinter
    class EventBus {
      +publish()
      +subscribe()
    }
    class Config

    BtApp --> BtCentral
    BtCentral <|.. BtCentralBleak
    AudioApp --> Audio
    Audio --> IMAAdpcmDecoder
    Audio --> WavWriter
    IrApp --> IrReceiver
    IrReceiver <|.. IrReceiverFlircIrTool
    AiApp --> AiClient
    AiClient <|.. GeminiClient
    UiTkinter --> EventBus
    App --> Config
```

### Sequence diagrams
**Scan -> Connect -> Stream audio -> Analyze**
```mermaid
sequenceDiagram
    participant M as main.py
    participant App
    participant UI as UiTkinter
    participant Bt as BtApp/BtCentralBleak
    participant Au as AudioApp/Audio
    participant AI as AiApp/GeminiClient
    participant Bus as EventBus

    M->>App: run()
    App->>UI: start UI with EventHandlers
    UI-->>Bus: subscribe to events

    UI->>App: onScan()
    App->>Bt: scan(timeout)
    Bt-->>App: devices[]
    App-->>UI: show devices

    UI->>App: onConnect(addr)
    App->>Bt: connect(addr)
    Bt-->>App: connected
    App-->>UI: connected

    Bt-->>Au: notify(AudioData, bytes)
    Au->>Au: decode ADPCM -> PCM
    Au->>Au: write WAV, update stats
    Au-->>Bus: publish AUDIO_* events
    UI-->>Bus: react & update labels

    UI->>AI: Analyze (button)
    AI->>AI: send_file(prompt, wav)
    AI-->>UI: summary text
```

**Start IR -> Monitor scancodes -> Stop**
```mermaid
sequenceDiagram
    participant UI as UiTkinter
    participant IR as IrApp
    participant Receiver as IrReceiverFlircIrTool
    participant Tool as irtools CLI
    participant Bus as EventBus

    UI->>IR: Start IR (button)
    IR->>Receiver: start(callback)
    Receiver->>Tool: irtools decode -l (test USB)
    Tool-->>Receiver: success/error

    alt USB Connected
        Receiver->>Tool: spawn irtools decode -l
        Receiver->>Receiver: start monitor thread

        loop Monitor output
            Tool-->>Receiver: scancode/repeat line
            Receiver->>IR: callback(pressed, key_code)
            IR-->>Bus: publish IR_KEY_EVENT
            Bus-->>UI: update display
        end
    else USB Not Connected
        Receiver-->>IR: RuntimeError
        IR-->>UI: show error
    end

    UI->>IR: Stop IR (button)
    IR->>Receiver: stop()
    Receiver->>Tool: terminate process
    IR-->>Bus: publish IR_BUTTONS_ENABLED(false)
```
### Activity diagrams
**Audio packet handling (host side)**
```mermaid
flowchart TD
    A[BLE notification: AudioData] --> B{Header present?}
    B -- yes --> C[Parse seq/len]
    B -- no --> C
    C --> D{Encoding enabled?}
    D -- ADPCM --> E[IMA ADPCM decode]
    D -- PCM --> F[Bypass decode]
    E --> G[Append PCM to WAV]
    F --> G
    G --> H[Update frame stats]
    H --> I[Publish AUDIO_* events]
```
## License
This project have the some license requirements as the main project.
Check [LICENSE.md](../../LICENSE.md) file for the license details.
