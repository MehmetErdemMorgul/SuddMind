<a id="top"></a>

<p align="center">
  <img src="Images/hero-en.svg" alt="SuddMind banner: eight pastel EEG waves on a dark navy background, with the line Your brainwaves call the break" width="100%">
</p>

<p align="center">
  <strong>English</strong> | <a href="README.tr.md">Türkçe</a>
</p>

SuddMind is an EEG-based study companion prototype. An ESP32 reads a single-channel headset, learns a personal baseline at the start of each session and detects sustained deviations from it on the device. A Python desktop application records the session and turns each alert into a short break suggestion on screen and in speech.

> [!IMPORTANT]
> SuddMind is a prototype, not a medical device. An alert means that the signal moved away from a personal EEG baseline. It does not prove attention loss, fatigue, stress or any medical condition.

<details open>
<summary><strong>Contents</strong></summary>

| Project | Engineering | Use | Reference |
|---|---|---|---|
| [Overview](#overview) | [System architecture](#architecture) | [Installation](#installation) | [Security and privacy](#security) |
| [Showcase](#showcase) | [Hardware](#hardware) | [Usage and commands](#usage) | [Scientific background](#science) |
| [Key features](#features) | [Network architecture](#network) | [MQTT communication](#mqtt) | [Limitations](#limitations) |
| [Device interface](#device) | [EEG signal processing](#signal) | [Repository structure](#structure) | [Future improvements](#future) |
| [SuddMind Studio](#studio) | [Personalized calibration](#calibration) | [Testing and validation](#testing) | [Documentation](#documentation) |
| [Experimental results](#results) | [Anomaly detection](#anomaly) | | [Author](#author) |
| | [AI-powered feedback](#ai) | | |
| | [Engineering challenges](#challenges) | | |

</details>

<a id="overview"></a>

## Project Overview

**You sat at your desk for four hours. How many of them were productive?** That question is the motivation behind SuddMind. A clock measures time at the desk, but not how that time was spent.

The current prototype implements the first step toward an answer: measuring when a person's EEG departs from their own baseline during desk work. It does not estimate productive time yet. That requires comparing EEG with real task output and is listed under [future improvements](#future).

| Part | What it does | Where it runs |
|---|---|---|
| EEG measurement | Reads eight band powers and signal quality | NeuroSky headset and ESP32 |
| Mathematical features | Averages bands in 10-second windows and applies a log transform | ESP32 |
| Statistical anomaly detection | Compares each window with the personal baseline | ESP32 |
| Generative feedback | Writes a short suggestion for a predefined break topic | SuddMind Studio through Gemini |

These four layers are separate. Gemini takes no part in the alert decision.

<a id="showcase"></a>

## Project Showcase

### SuddMind Studio

<table>
  <tr>
    <td width="50%"><img src="Images/Studio/SuddMind-01-Calibration.png" alt="SuddMind Studio during calibration, with 12 of 18 valid epochs complete and six live EEG charts" width="100%"></td>
    <td width="50%"><img src="Images/Studio/SuddMind-02-Monitoring.png" alt="SuddMind Studio while monitoring, with calibration complete and a deviation score of 1.19" width="100%"></td>
  </tr>
  <tr>
    <td><strong>Calibration.</strong> The personal baseline is being built: 12 of 18 epochs.</td>
    <td><strong>Monitoring.</strong> Each new window is scored against the baseline.</td>
  </tr>
  <tr>
    <td><img src="Images/Studio/SuddMind-03-Feedback.png" alt="SuddMind Studio in the break state, with a deviation of 3.29 and a Gemini suggestion in the log" width="100%"></td>
    <td><img src="Images/Studio/SuddMind-04-Report.png" alt="SuddMind Studio session report window with a summary, break log and eight-band comparison" width="100%"></td>
  </tr>
  <tr>
    <td><strong>Feedback.</strong> A sustained deviation starts a break and requests a suggestion.</td>
    <td><strong>Report.</strong> The session closes with a summary and a study plan.</td>
  </tr>
</table>

*Illustrative interface previews generated with representative sample data (`ÖRNEK VERİ` means "sample data"). They are not experimental evidence, and their wording and layout may differ from the running application. Recorded observations are in [Experimental Results](#results).*

### Device

<table>
  <tr>
    <td width="50%"><img src="Images/Device/SuddMind-TFT.png" alt="Nine TFT screens: welcome, connecting, weak contact, calibration, ready, monitoring, break, AI coach and session finished" width="100%"></td>
    <td width="50%"><img src="Images/Device/SuddMind-Coach.gif" alt="Animated TFT break screen with a Turkish suggestion scrolling between two lines" width="100%"></td>
  </tr>
  <tr>
    <td><strong>Screen set.</strong> Nine states of the 128 × 128 display.</td>
    <td><strong>AI feedback.</strong> The suggestion scrolls during a break.</td>
  </tr>
</table>

*Rendered from the firmware display code using example inputs. These are not photographs of the physical device.*

<!-- TODO: Add photographs of the assembled prototype when available. -->
<!-- TODO: Add a demonstration video when available. -->

<a id="features"></a>

## Key Features

| Feature | Implementation |
|---|---|
| Personal baseline | 18 valid windows at the start of each session, with no pretrained model |
| On-device decision | Z-scores, threshold and consecutive-window rule computed on the ESP32 |
| Signal gating | Stale data, poor contact and corrupted packets are rejected |
| Two radios at once | Bluetooth Classic for the headset, Wi-Fi with TLS for the cloud |
| Two-way messaging | Telemetry to the desktop, suggestions back to the TFT |
| Live visualization | Five band charts and the theta/beta ratio over the last 60 seconds |
| Contextual feedback | Turkish text on the TFT and in Studio, plus synthesized speech |
| Session records | JSON document, packet journal and text report for each session |

<a id="architecture"></a>

## System Architecture

![System architecture: NeuroSky connects to the ESP32 over SPP, the ESP32 and SuddMind Studio exchange data through EMQX Cloud over TLS, and Studio uses Gemini and Edge TTS](Images/system-architecture-en.png)

1. The headset sends EEG packets to the ESP32 over Bluetooth Classic SPP.
2. The ESP32 parses and validates them, extracts features and scores the deviation.
3. Telemetry travels through EMQX Cloud to SuddMind Studio, normally once per second.
4. On an alert, Studio requests a suggestion, plays it as speech and returns a short version to the device.
5. When the session ends, Studio writes the record and prepares a report.

| Layer | Technologies used in the source code |
|---|---|
| Firmware | C++ on the Arduino framework, FreeRTOS task and queue, Adafruit GFX and ST7735, Preferences |
| Connectivity | BluetoothSerial, WiFi, PubSubClient, ESP_SSLClient (BearSSL) |
| Desktop | Python, Tkinter, Matplotlib, Paho MQTT, pygame |
| External services | EMQX Cloud, Google Gemini API, Edge TTS |

<a id="hardware"></a>

## Hardware Components

| Component | Role |
|---|---|
| ESP32 Dev Module | Acquisition, signal processing, decision, display and networking |
| NeuroSky MindWave Mobile 2 | Single-channel forehead EEG |
| 1.44-inch ST7735 TFT | 128 × 128 pixel status and feedback display over SPI |
| Computer with speakers | Runs SuddMind Studio and plays speech |

The headset uses Bluetooth Classic, so ESP32 variants that only support Bluetooth Low Energy are not compatible.

![Wiring between the ESP32 Dev Module and the ST7735 TFT display](Images/esp32-tft-wiring-en.png)

<details>
<summary><strong>Pin table</strong></summary>

| ESP32 | TFT | Purpose |
|---|---|---|
| 3V3 | VCC and LED | Power and backlight, split from one output |
| GND | GND | Common ground |
| GPIO 18 | SCK | SPI clock |
| GPIO 23 | SDA | SPI data (MOSI) |
| GPIO 14 | A0 | Data / command (DC) |
| GPIO 33 | RESET | Reset |
| GPIO 13 | CS | Chip select |

`Config.h` also assigns GPIO 19 to MISO, but this display module has no MISO connection. The I2S audio pins defined there are not used by the current firmware.

</details>

<a id="device"></a>

## Device Interface

The firmware chooses the screen from the session state and signal quality. Three header icons show the Wi-Fi, Bluetooth and MQTT status.

| Screen | Shown when |
|---|---|
| Welcome | No session is active |
| Waiting for EEG | The headset is not connected, or data has not arrived |
| Signal warning | Contact is weak, the signal is lost or data is stale |
| Calibration | Fewer than 18 valid windows have been collected |
| Ready | Calibration has finished; shown for up to three seconds |
| Monitoring | Session time, theta/beta ratio and deviation score |
| Break | An alert is active; shows the AI suggestion if one arrives |
| Finished | Session duration and alert count |

The display is drawn in two-row strips, and unchanged strips are not sent again. The interface text and embedded font support Turkish characters.

<a id="studio"></a>

## SuddMind Studio

SuddMind Studio is a Tkinter desktop application with a Turkish interface. It subscribes to the device telemetry, validates every packet and draws delta, theta, alpha, beta, gamma and theta/beta charts with Matplotlib. The alpha, beta and gamma charts also show their sub-bands.

| Output in `oturumlar/` | Content |
|---|---|
| `Oturum N.json` | Metadata, unique measurements, events and descriptive statistics |
| `kayit_gunlugu/Oturum N.jsonl` | Journal of received packets |
| `Oturum N - Analiz.txt` | Session report and study plan |

Studio only records packets it receives. If it connects late, the report states that the beginning is missing.

<a id="network"></a>

## Network Architecture

![Network diagram: telemetry flows from the ESP32 through EMQX Cloud to Studio, and feedback flows back](Images/mqtt-links-en.png)

The ESP32 and the computer can be on different networks because both connect out to EMQX Cloud over TLS on port 8883. The ESP32 uses 2.4 GHz Wi-Fi and BearSSL through ESP_SSLClient. Studio uses Paho MQTT and requires TLS 1.2 or later.

If the cloud connection is unavailable, Bluetooth starts after 45 seconds. Measurement, calibration and alerts then continue on the device, but nothing reaches Studio.

<a id="signal"></a>

## EEG Signal Processing

### Measured bands

The headset reports eight band powers about once per second. The ranges below come from the NeuroSky protocol. The values are unitless and only meaningful relative to one another and over time.

| Band | Range (Hz) | Used for the alert | Interpretation note |
|---|---:|:---:|---|
| Delta | 0.5–2.75 | No | Overlaps with blink and eye-movement artifacts |
| Theta | 3.5–6.75 | **Yes** | Can vary with mental effort, working memory and sleepiness |
| Low alpha | 7.5–9.25 | **Yes** | Can move differently from high alpha |
| High alpha | 10–11.75 | **Yes** | Affected by whether the eyes are open or closed |
| Low beta | 13–16.75 | **Yes** | Can vary with activity during a task |
| High beta | 18–29.75 | No | Can include muscle activity |
| Low gamma | 31–39.75 | No | Sensitive to muscle noise |
| Mid gamma | 41–49.75 | No | Sensitive to face, forehead and jaw muscles |

All eight bands are calibrated, scored and recorded because they describe the overall change (Global RMS) and help select the type of suggestion. Only theta, low alpha, high alpha and low beta can trigger an alert. This is a design choice of the prototype. It has not been optimized or validated against labeled attention data.

### From bytes to features

1. **Parse.** A state machine finds the two `0xAA` sync bytes, checks the length (up to 169 bytes) and verifies the checksum. A packet updates the data only after it has been parsed completely.
2. **Gate.** Poor Signal must be 0, and signal and band data must be no more than 2.5 seconds old.
3. **Window.** Samples are grouped into 10-second windows. At least 8 valid samples are required, with 0.5 to 2.5 seconds between consecutive samples.
4. **Reset on failure.** Poor contact, a skipped sample or a zero core band discards the unfinished window.
5. **Average.** Each band is averaged over the $N$ samples in the window:

```math
\bar{P}_b = \frac{1}{N}\sum_{i=1}^{N} P_{b,i}
```

### Derived ratios

```math
\begin{aligned}
\frac{\theta}{\beta} &= \frac{P_{\theta}}{P_{\text{low }\beta} + P_{\text{high }\beta}} \\[6pt]
\frac{\theta}{\alpha} &= \frac{P_{\theta}}{P_{\text{low }\alpha} + P_{\text{high }\alpha}} \\[6pt]
EI &= \frac{P_{\beta}}{P_{\alpha} + P_{\theta}}
\end{aligned}
```

The theta/beta ratio, theta/alpha ratio and engagement index ($EI$) are recorded as supporting information. They do not affect the alert.

<a id="calibration"></a>

## Personalized Calibration

Every session starts without a baseline. The first 18 valid windows, at least 180 seconds of data, define it. Poor contact makes calibration take longer.

Each window average is log-transformed:

```math
x_b = \log_{10}\left(1 + \bar{P}_b\right)
```

Welford's algorithm updates the mean and variance online, so earlier windows do not need to be stored:

```math
\begin{aligned}
\delta_n &= x_n - \mu_{n-1} \\
\mu_n &= \mu_{n-1} + \frac{\delta_n}{n} \\
M_{2,n} &= M_{2,n-1} + \delta_n\left(x_n - \mu_n\right) \\
\sigma &= \sqrt{\frac{M_{2,n}}{n-1}}
\end{aligned}
```

The baseline is fixed once calibration is complete. A break keeps it. A Bluetooth reconnection during an active session restarts calibration.

<a id="anomaly"></a>

## Anomaly Detection Algorithm

![Decision pipeline: measure, window, calibrate, monitor and decide](Images/decision-flow-en.png)

The detector is a personalized statistical model. It is not a trained neural network, and it has no training data beyond the current session's calibration.

**1. Z-score for each band.** The floor of 0.05 prevents very small deviations from producing extreme scores:

```math
Z_b = \frac{x_b - \mu_b}{\max\left(\sigma_b,\ 0.05\right)}
```

**2. Summary scores.** $C$ is the set of core bands: theta, low alpha, high alpha and low beta.

```math
\begin{aligned}
\mathrm{Global\ RMS} &= \sqrt{\frac{1}{8}\sum_{b=1}^{8} Z_b^2} \\[6pt]
\mathrm{Core\ RMS} &= \sqrt{\frac{1}{4}\sum_{b \in C} Z_b^2} \\[6pt]
\mathrm{Core\ Max} &= \max_{b \in C}\left|Z_b\right|
\end{aligned}
```

**3. Decision.** An alert requires two consecutive valid windows, $k-1$ and $k$:

```math
\mathrm{Alert}_k \iff \min\left(\mathrm{Core\ Max}_{k-1},\ \mathrm{Core\ Max}_{k}\right) \ge 2.87
```

| Score | Purpose |
|---|---|
| Core Max | Makes the alert decision |
| Core RMS | Describes the combined deviation of the four core bands |
| Global RMS | Describes the combined deviation of all eight bands |

- The absolute value is used, so increases and decreases both count.
- The two windows do not have to exceed the threshold in the same band.
- A gap of more than 15 seconds, or a missing window, resets the count.
- The 2.87 threshold is an experimental setting. It is not clinically validated.

<a id="ai"></a>

## AI-Powered Feedback

The ESP32 decides **whether** to suggest a break. Studio decides **what kind** of suggestion fits, and Gemini writes the sentence.

| Studio checks the pre-alert measurement in this order | Break topic |
|---|---|
| High beta and at least one gamma band have Z ≥ 2.87 | Relax shoulders and hands |
| Low or high alpha has Z ≥ 2.87 | Look into the distance |
| Theta has Z ≥ 2.87 | Split the task into a small step |
| None of the above, or a manual alert | General break |

| Stage | Behavior |
|---|---|
| Alert | Studio requests a two-sentence Turkish suggestion for the selected topic |
| TFT | A sentence of up to 55 characters is sent to the device and scrolls on the break screen |
| Voice | Edge TTS reads the same short sentence in Turkish on the computer |
| Session end | Studio calculates the summary locally, then asks Gemini for a study plan on one general technique |

Gemini is used through its public API. It was not fine-tuned or trained for this project. The code currently names `gemini-3.5-flash-lite` as the main model and `gemini-3.1-flash-lite` as the backup.

<details>
<summary><strong>Error handling and fallback behavior</strong></summary>

| Situation | Behavior |
|---|---|
| Gemini error or unusable text | Up to three attempts, switching to the backup model. No new attempt starts after 10 seconds |
| Authentication or quota error (401, 403, 429) | Attempts stop and the error appears in Studio |
| All attempts fail | No suggestion is sent. The device keeps its standard break screen |
| No API key | Measurement and recording continue. Suggestions and speech are off |
| Edge TTS error | The written suggestion remains available |
| Late suggestion | Discarded if the break has already changed or ended |
| No study plan | The report is saved with the local measurement summary |

</details>

**Studio must be running** for charts, recording, suggestions, speech and the final report. Without it, the ESP32 can still calibrate, detect deviations and show the standard break screen. Suggestions depend on internet access and on the availability and quota of the external services.

The data sent to these services is described under [Security and Privacy](#security).

<a id="challenges"></a>

## Engineering Challenges and Solutions

| Problem | Root cause | Engineering solution | Outcome |
|---|---|---|---|
| Device restarted when Bluetooth started after a TLS connection | Free heap had dropped by about 46 KB after the TLS connection; low heap is the likely cause | Moved to BearSSL with bounded 4,096-byte receive and 1,024-byte transmit buffers | Bluetooth and cloud ran together in the tested configuration |
| Wi-Fi, TLS and Bluetooth Classic share limited memory | All need heap during startup | Bluetooth waits for MQTT, or starts after 45 seconds; heap is logged at each stage | Controlled startup order |
| A 2,308-byte allocation failure during a test | Not identified; fragmentation has not been confirmed or ruled out | Allocation-failure hook and logs for free, minimum and largest heap block | **Open** |
| Device and computer on different networks, or connection drops | Both sides need a broker reachable from any network | EMQX Cloud, automatic reconnection and decoded error messages | Works across networks; telemetry sent while offline is lost |
| Corrupted or partial EEG packets | Bluetooth SPP is a byte stream without message boundaries | State-machine parser with length and checksum validation | Invalid packets do not change the data; covered by self-tests |
| Bands looked fresh while Poor Signal was 200 | Data freshness and sensor contact are independent | Both conditions are checked before a sample is accepted | Such samples stay out of calibration |
| Gemini or speech service unavailable | External network, quota or service failure | Time limits, backup model and local summary | The local decision is unaffected; a suggestion may be missing |
| A suggestion could arrive for the wrong break | Text is generated asynchronously | Session ID and alert number are matched on both sides | Late suggestions are discarded |

### TLS memory comparison

| TLS setup | Observed heap difference after MQTT/TLS connection |
|---|---:|
| Initial implementation | about 46 KB |
| BearSSL implementation | about 11.6 KB |
| **Difference** | **about 75% lower** |

These figures are heap differences observed in specific connection tests. They describe the connection only. They do not mean that total device memory use fell by 75%.

### Remaining stability issues

In one test the display stayed on the break screen and the charts stopped. Sending `n` resumed the session with calibration still at 18/18. The 2,308-byte allocation failure occurred in the same test, but there is not enough evidence to link the two events.

<a id="results"></a>

## Experimental Results

These values come from serial monitor output recorded in a live session with **one participant**. They are separate from the sample data in the interface previews.

![Core Max in five selected windows compared with the 2.87 threshold. Only the first eyes-closed trial exceeds it](Images/live-trial-en.png)

| Activity | Core Max | Device state |
|---|---:|---|
| Reading, 60 s | 1.75 | No alert |
| Reading, 120 s | 1.19 | No alert |
| Eyes closed, first trial | 3.29 | Alert |
| Short video | 1.76 | No alert |
| Eyes closed, repeat | 0.68 | No alert |

Each bar is one valid 10-second window, not an average for the activity.

- **Baseline deviation.** The selected reading and video windows stayed between 1.19 and 1.76.
- **Alpha change and threshold crossing.** In the first eyes-closed trial, the high-alpha Z-score reached 3.2852. The device recorded two consecutive crossings and raised an alert. The suggestion was heard on the computer.
- **Later windows.** Core Max was below the threshold in the selected video and repeat windows. This is not evidence that a break caused recovery.
- **Repeatability.** The repeated eyes-closed trial did not raise an alert, so the same action did not produce the same response each time.

The session shows that the chain works from measurement to spoken feedback. It does not measure detection accuracy. No independent attention or performance measure was collected, and no statistical test was performed.

<a id="installation"></a>

## Installation and Configuration

You need the [hardware above](#hardware), the Arduino IDE, Python 3, an EMQX Cloud deployment and, for suggestions, a Gemini API key.

```bash
git clone https://github.com/MehmetErdemMorgul/SuddMind.git
cd SuddMind
```

<details>
<summary><strong>1. EMQX Cloud</strong></summary>

1. Create a deployment with TLS on port 8883 and note its address.
2. Create one user for the ESP32 and another for Studio.
3. Download the CA certificate.
4. Limit each user to the topics it needs:

| User | Publish | Subscribe |
|---|---|---|
| ESP32 | `suddmind/YOUR_DEVICE_ID/telemetry` | `suddmind/YOUR_DEVICE_ID/feedback` |
| Studio | `suddmind/YOUR_DEVICE_ID/feedback` | `suddmind/YOUR_DEVICE_ID/telemetry` |

The device ID is created on first boot, so complete the topic permissions after uploading the firmware.

</details>

<details>
<summary><strong>2. ESP32 firmware</strong></summary>

1. Install the ESP32 board package in the Arduino IDE and select **ESP32 Dev Module**.
2. Install **Adafruit GFX Library**, **Adafruit ST7735 and ST7789 Library**, **PubSubClient** and **ESP_SSLClient**.
3. Open `Script/SuddMind/SuddMind.ino`.
4. Fill in `Secrets.h`. The placeholders in the source file are in Turkish:

```cpp
#define WIFI_SSID      "YOUR_WIFI_SSID"        // 2.4 GHz network
#define WIFI_PASSWORD  "YOUR_WIFI_PASSWORD"
#define EEG_BT_ADDRESS "YOUR_HEADSET_ADDRESS"  // AA:BB:CC:DD:EE:FF
#define MQTT_HOST      "YOUR_MQTT_HOST"        // no mqtts:// and no port
#define MQTT_USERNAME  "YOUR_MQTT_USERNAME"    // ESP32 user
#define MQTT_PASSWORD  "YOUR_MQTT_PASSWORD"
```

5. In `Certificate.h`, replace the placeholder block with the full CA certificate, including the `BEGIN` and `END` lines.
6. Upload the firmware, open the serial monitor at **115200 baud** and restart the board.
7. Copy the 16-character device ID from this line:

```text
Telemetry Topic: suddmind/YOUR_DEVICE_ID/telemetry
```

If the sketch does not fit, choose a partition scheme with a larger application area under **Tools > Partition Scheme**.

</details>

<details>
<summary><strong>3. SuddMind Studio</strong></summary>

```bash
pip install "paho-mqtt>=2" matplotlib google-genai edge-tts pygame-ce
```

Fill in the settings at the top of `Script/SuddMindStudio/main.py`:

| Setting | Value |
|---|---|
| `BROKER` | `YOUR_MQTT_HOST` |
| `ROOT_CA` | The same CA certificate used on the ESP32 |
| `USERNAME` | The MQTT user created for Studio |
| `TOPIC` | `suddmind/YOUR_DEVICE_ID/telemetry` |

Studio asks for the MQTT password and Gemini API key at startup. To avoid the prompts, set them for the current PowerShell window:

```powershell
$env:SUDDMIND_MQTT_PASSWORD = "YOUR_MQTT_PASSWORD"
$env:GEMINI_API_KEY = "YOUR_GEMINI_API_KEY"
```

</details>

<a id="usage"></a>

## Usage and Serial Commands

1. Put on the headset. The forehead sensor and ear clip must touch the skin.
2. Power the ESP32 and wait for the connection icons.
3. Start Studio:

   ```bash
   cd Script/SuddMindStudio
   python main.py
   ```

4. Send `s` in the serial monitor to start a session.
5. Work normally until calibration reaches 18/18.
6. After a break, send `n` to continue.
7. Send `e` to finish, and keep Studio open until the report is ready.

Commands are single **lowercase** letters.

| Command | Session control | Command | Status and tests |
|:---:|---|:---:|---|
| `s` | Start a session | `v` | Overall system status |
| `a` | Trigger a break manually | `h` | Heap status |
| `n` | Resume after a break | `b` | Bluetooth status |
| `e` | End the session | `g` | EEG parser status |
| `r` | Return to the welcome screen | `p` | Last feature window |
| | | `l` | Calibration and score status |
| | | `t` | EEG parser self-test |
| | | `f` | Feature extractor self-test |
| | | `m` | Anomaly model self-test |
| | | `i` | Feature-to-model integration test |

`r` does not create a report. Use `e` first.

<details>
<summary><strong>Troubleshooting</strong></summary>

Device and Studio messages are in Turkish and are shown here as they appear.

| Symptom | Check |
|---|---|
| `Gecersiz EEG adresi` (invalid EEG address) | Headset address format |
| `Sertifika yüklenemedi` (certificate not loaded) | `ROOT_CA` still contains the placeholder |
| TCP or TLS error on the ESP32 | Broker address, certificate and internet access |
| MQTT connected but no data | Device ID in `TOPIC` and broker permissions |
| `Zayıf temas` (weak contact) or `Sinyal yok` (no signal) | Forehead sensor, ear clip and headset battery |
| Calibration does not progress | Poor Signal must be 0 without interruptions |
| Device stays on the break screen | Send `n` |
| Restart when Bluetooth starts | Heap status with `h` |

</details>

<a id="mqtt"></a>

## MQTT Communication

| Topic | Direction | Content |
|---|---|---|
| `suddmind/{device_id}/telemetry` | ESP32 to Studio | Bands, signal quality, calibration, scores and session state |
| `suddmind/{device_id}/feedback` | Studio to ESP32 | Session ID, alert count and suggestion |

Both topics use QoS 0 without retained messages. Invalid measurements are sent as `null` instead of estimated values.

<details>
<summary><strong>Message examples</strong></summary>

Shortened telemetry with example values:

```json
{
  "device": "SuddMind",
  "sequence": 317,
  "state": "ACTIVE",
  "session_id": "0123456789abcdef",
  "duration_s": 300,
  "warning_count": 0,
  "eeg_status": "VALID",
  "signal_quality": 0,
  "calibration_state": "READY",
  "calibration_count": 18,
  "calibration_target": 18,
  "measurement_valid": true,
  "anomaly_score": 1.19,
  "anomaly": false
}
```

Feedback:

```json
{"session_id":"0123456789abcdef","warning_count":1,"tft":"20 saniye uzağa bak."}
```

The firmware accepts feedback only during a break, and only if the session ID and alert count match.

</details>

<a id="structure"></a>

## Repository Structure

```text
SuddMind/
├── Articles/              Research papers and the NeuroSky protocol
├── Images/                Banner and technical diagrams
│   ├── Device/            TFT previews and animation
│   └── Studio/            Studio interface previews
├── Script/
│   ├── SuddMind/          ESP32 firmware
│   └── SuddMindStudio/    Python desktop application
├── README.md
└── README.tr.md
```

<details>
<summary><strong>Source files</strong></summary>

| Firmware | Responsibility |
|---|---|
| `SuddMind.ino` | Main loop, serial commands and coordination |
| `BluetoothManager` | Headset connection in a FreeRTOS task and byte queue |
| `EEGManager` | ThinkGear packet parsing |
| `FeatureExtractor` | 10-second windows and features |
| `MLManager` | Calibration, scores and decision |
| `SessionManager` | Idle, active, break and finished states |
| `WiFiManager`, `MQTTManager` | Network, telemetry and feedback |
| `DisplayManager` | Embedded fonts, screens and scrolling text |
| `EEGData.h`, `EEGTelemetry.h` | Shared data structures |
| `Config.h` | Pins and intervals |
| `Secrets.h`, `Certificate.h` | Credentials and CA certificate; must be filled in |

| Studio | Responsibility |
|---|---|
| `main.py` | Interface, MQTT, charts, records and reports |
| `AIManager.py` | Break topic selection and Gemini requests |
| `VoiceManager.py` | Turkish speech with Edge TTS |
| `mqtt_config.json` | Old topic setting; not read by the current code |

</details>

<a id="testing"></a>

## Testing and Validation

| Test | How to run | Coverage |
|---|---|---|
| Packet parser | `t` on the device | Valid packet, negative raw value, bad checksum, malformed payload |
| Feature extractor | `f` on the device | Averages and ratios, duplicates, poor signal, data gaps |
| Anomaly model | `m` on the device | 15 checks, including variance, thresholds, stale data and recovery |
| Integration | `i` on the device | Mapping of all eight bands into the model |
| Break topic selection | `python AIManager.py --offline` | Five cases without internet or an API key |
| Speech | `python VoiceManager.py` | Audio output; needs internet access |

These tests use synthetic inputs and check software behavior. They do not validate the detector against human attention. The repository has no automated build or continuous integration yet.

<a id="security"></a>

## Security and Privacy

| Area | Current implementation |
|---|---|
| Transport | MQTT over TLS on port 8883 |
| Server verification | The ESP32 checks the server against the configured CA using network time. Studio also checks the host name |
| Authentication | Separate MQTT user names and passwords can be used for the device and Studio |
| Studio credentials | MQTT password and API key are entered at startup or read from environment variables, not stored in code |
| Device credentials | Stored as plain text in `Secrets.h` and in the firmware |
| Session records | Stored locally as unencrypted JSON and text files |

| Service | Data it receives |
|---|---|
| EMQX Cloud | Band powers, scores and session state |
| Gemini | Interpretation rules, a general break or study topic and recent suggestions; no EEG values |
| Edge TTS | The sentence to be spoken |

The break topic sent to Gemini is chosen from the EEG scores, so it carries limited indirect information about the measurement. Raw EEG samples are not sent to any cloud service.

**Remaining limitations.** Flash encryption is not configured by the project, serial commands have no authentication, and the serial log shows the Wi-Fi name, IP address and device ID. EEG recordings are personal data. Never publish `oturumlar/`, a completed `Secrets.h` or a completed `main.py`. No regulatory compliance is claimed.

<a id="science"></a>

## Scientific Background

These papers inform how the project interprets EEG. They do not validate SuddMind: they used multichannel equipment, controlled tasks and different methods, so their accuracy figures do not apply here.

| Study | Relevant observation | Relation to the project |
|---|---|---|
| Tanaka et al. (2012) | A demanding 2-back task raised midline theta and lowered posterior alpha and beta. An easier task produced no EEG change, although participants reported fatigue | EEG change depends on the task, so no alert does not mean no fatigue |
| Trejo et al. (2015) | Frontal theta rose by 29% and parietal alpha by 44% during prolonged arithmetic. Individual models separated alert and fatigued periods | Supports comparing people with their own baseline |
| Li et al. (2020) | At rest, relative low alpha rose while high alpha fell | Supports tracking the two alpha sub-bands separately |
| Yang et al. (2026) | Fatigue classification reached 90.37% with eyes closed and 86.54% with eyes open | Eye state is part of the measurement condition |
| Aricò et al. (2016) | Support triggered by an individual EEG workload threshold reduced workload in air traffic control simulations | A comparable pattern of calibration, threshold and support |
| Enriquez-Geppert et al. (2017) | Reviews feedback system design, artifacts, individualization and control groups | Guides future study design; SuddMind is not neurofeedback training |

**Supported by the literature:** personal differences matter, theta and alpha can change during demanding work, and the direction of alpha change depends on conditions.

**Project-specific choices:** 10-second windows, 18 calibration windows, the 0.05 floor, the four core bands, the 2.87 threshold and the two-window rule.

<details>
<summary><strong>References</strong></summary>

1. Tanaka, M., Shigihara, Y., Ishii, A., Funakura, M., Kanai, E., & Watanabe, Y. (2012). Effect of mental fatigue on the central nervous system: an electroencephalography study. *Behavioral and Brain Functions, 8*, 48. [doi:10.1186/1744-9081-8-48](https://doi.org/10.1186/1744-9081-8-48)
2. Trejo, L. J., Kubitz, K., Rosipal, R., Kochavi, R. L., & Montgomery, L. D. (2015). EEG-based estimation and classification of mental fatigue. *Psychology, 6*, 572–589. [doi:10.4236/psych.2015.65055](https://doi.org/10.4236/psych.2015.65055)
3. Li, G., Huang, S., Xu, W., Jiao, W., Jiang, Y., Gao, Z., & Zhang, J. (2020). The impact of mental fatigue on brain activity: a comparative study both in resting state and task state using EEG. *BMC Neuroscience, 21*, 20. [doi:10.1186/s12868-020-00569-1](https://doi.org/10.1186/s12868-020-00569-1)
4. Yang, X., Zhou, J., Chen, Z., Jing, Y., Xie, Y., Yu, H., Yao, Y., Jiang, C., & Li, C. (2026). Assessing cumulative mental fatigue via EEG-based machine learning in a multiday high-intensity contest. *Journal of Integrative Neuroscience, 25*(6), 49347. [doi:10.31083/JIN49347](https://doi.org/10.31083/JIN49347)
5. Aricò, P., Borghini, G., Di Flumeri, G., Colosimo, A., Bonelli, S., Golfetti, A., Pozzi, S., Imbert, J.-P., Granger, G., Benhacene, R., & Babiloni, F. (2016). Adaptive automation triggered by EEG-based mental workload index: a passive brain-computer interface application in realistic air traffic control environment. *Frontiers in Human Neuroscience, 10*, 539. [doi:10.3389/fnhum.2016.00539](https://doi.org/10.3389/fnhum.2016.00539)
6. Enriquez-Geppert, S., Huster, R. J., & Herrmann, C. S. (2017). EEG-neurofeedback as a tool to modulate cognition and behavior: a review tutorial. *Frontiers in Human Neuroscience, 11*, 51. [doi:10.3389/fnhum.2017.00051](https://doi.org/10.3389/fnhum.2017.00051)
7. NeuroSky, Inc. (2015). *MindSet Communications Protocol*.

</details>

<a id="limitations"></a>

## Limitations

- **One channel.** The headset measures only at the forehead. Parietal and occipital findings in the literature cannot be tested directly.
- **Artifacts.** Blinks, muscle activity and movement can affect the bands. A Poor Signal value of 0 does not mean that all artifacts have been removed.
- **Unvalidated threshold.** The value 2.87 has not been tested against labeled attention or performance data.
- **One participant.** The recorded observations cannot be generalized.
- **Fixed baseline.** Gradual changes in sensor contact or physiology during a long session may appear as deviation.
- **Desktop dependency.** Recording, suggestions, speech and reports need Studio.
- **Manual control.** Sessions are controlled through the serial monitor.

<a id="future"></a>

## Future Improvements

Nothing in this section is implemented.

| Area | Planned work |
|---|---|
| Productive time | Match EEG with task output and self-ratings to test whether productive hours can be estimated |
| Validation | Multi-participant studies with varied tasks and independent performance measures |
| Detection | Adaptive threshold optimization, better artifact rejection and evaluation of more advanced models |
| Software | Independent cloud-based AI service and mobile application support |
| Hardware | Standalone audio, physical controls, custom PCB and enclosure |
| Reliability | Further memory optimization and long-duration tests |

<details>
<summary><strong>Long-term research idea: supporting ADHD assessment</strong></summary>

Long recordings made during everyday desk work could one day be studied as additional information for specialists who assess attention-deficit/hyperactivity disorder (ADHD). This would require clinical partners, ethics approval and a dedicated study.

- In 2013 the FDA authorized NEBA, an aid based on the EEG theta/beta ratio, only to support a clinician's evaluation and [not as a stand-alone test](https://www.accessdata.fda.gov/cdrh_docs/pdf11/k112711.pdf).
- The American Academy of Neurology advises that this ratio [should not be used to confirm an ADHD diagnosis](https://pmc.ncbi.nlm.nih.gov/articles/PMC5135022) outside research.
- NEBA measures at Cz, on top of the head. SuddMind measures at the forehead, so those results cannot be transferred.

SuddMind cannot diagnose or rule out ADHD. Anyone with concerns about ADHD should consult a qualified health professional.

</details>

<a id="documentation"></a>

## Documentation

| Document | Content |
|---|---|
| [README.tr.md](README.tr.md) | Turkish version of this document |
| [Articles/](Articles) | The papers listed above, a Turkish translation of Li et al. and the NeuroSky protocol |
| [Images/](Images) | Technical diagrams and interface previews |
| [Script/SuddMind/](Script/SuddMind) | Firmware source code |
| [Script/SuddMindStudio/](Script/SuddMindStudio) | Desktop source code |

<!-- TODO: Link the project report and technical diagram PDFs if they are added back to the repository. -->

<a id="author"></a>

## Author

**Mehmet Erdem Morgül**<br>
Information Systems Engineering, Kocaeli University<br>
[github.com/MehmetErdemMorgul](https://github.com/MehmetErdemMorgul)

<p align="right"><a href="#top">Back to top</a></p>
