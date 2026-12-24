<a id="english"></a>

<p align="center">
  <img src="Images/hero-en.svg" alt="SuddMind: Your brainwaves call the break" width="100%">
</p>

<h1 align="center">🧠 SuddMind: Your Brainwaves Call the Break ⚡</h1>

<p align="center">
  <strong>An EEG study companion that learns your baseline, spots the drift and tells you to breathe.</strong>
</p>

<p align="center">
  <strong>🇬🇧 English</strong> &nbsp;•&nbsp; <a href="#turkce">🇹🇷 Türkçe</a>
</p>

<p align="center">
  <a href="#en-how">How it works</a> •
  <a href="#en-bands">EEG bands</a> •
  <a href="#en-decision">Alert logic</a> •
  <a href="#en-results">Results</a> •
  <a href="#en-hardware">Hardware</a> •
  <a href="#en-setup">Setup</a> •
  <a href="#en-usage">Usage</a><br>
  <a href="#en-mqtt">MQTT</a> •
  <a href="#en-structure">Structure</a> •
  <a href="#en-privacy">Privacy</a> •
  <a href="#en-tests">Tests</a> •
  <a href="#en-science">Science</a> •
  <a href="#en-limits">Limits</a> •
  <a href="#en-trouble">Troubleshooting</a>
</p>

How much do EEG readings change when someone goes from reading a text to closing their eyes or watching a video? SuddMind explores that question by building a personal baseline at the start of every session and comparing each new measurement against it.

| | |
|---|---|
| 🎧 **Measure** | One forehead channel, 8 EEG bands |
| 🎯 **Calibrate** | 18 valid windows, at least 3 minutes |
| ⚙️ **Decide** | On the ESP32, over two consecutive 10-second windows |
| 💬 **Respond** | Short text on the TFT, spoken Turkish on the computer |
| 📊 **Record** | A separate JSON file and analysis report for every session |

> [!IMPORTANT]
> SuddMind is a prototype, not a medical device. An alert only means that the signal moved away from a personal EEG baseline. On its own, it does not prove inattention, fatigue or stress.

<a id="en-how"></a>

## 🚀 How it works

![SuddMind system architecture: data flow between NeuroSky, the ESP32, EMQX Cloud and SuddMind Studio](Images/system-architecture-en.png)

1. **The headset measures.** NeuroSky MindWave Mobile 2 sends band powers and signal quality to the ESP32 over Bluetooth.
2. **The ESP32 decides.** It validates packets, summarizes them in 10-second windows and computes the deviation from the baseline.
3. **Studio shows and records.** Measurements reach the computer through EMQX Cloud. Charts update live and the session is written to disk.
4. **A tip travels back.** On an alert, Studio asks Gemini for a short tip, speaks it aloud and scrolls it across the device screen.
5. **The session is reported.** When it ends, you get a measurement summary and a plan for the next study session.

The threshold is evaluated on the device, so the alert decision does not depend on Gemini. The ESP32 and the computer can be on different networks.

<a id="en-bands"></a>

## 🌊 The EEG bands

The headset reports the power of eight bands about once per second. The ranges come from the NeuroSky communications protocol.

| Band | Range | Used for alerts | Keep in mind |
|---|---|:---:|---|
| Delta | 0.5 – 2.75 Hz | – | Affected by blinks and eye movement |
| Theta | 3.5 – 6.75 Hz | ✓ | Can change with mental effort, working memory and sleepiness |
| Low alpha | 7.5 – 9.25 Hz | ✓ | Can move in a different direction from high alpha |
| High alpha | 10 – 11.75 Hz | ✓ | Affected by whether the eyes are open or closed |
| Low beta | 13 – 16.75 Hz | ✓ | Can change with mental activity during a task |
| High beta | 18 – 29.75 Hz | – | Can also be affected by muscle activity |
| Low gamma | 31 – 39.75 Hz | – | Sensitive to muscle noise |
| Mid gamma | 41 – 49.75 Hz | – | Can be affected by face, forehead and jaw muscles |

These values have no unit. They only make sense relative to each other and to their own history. The headset also sends 512 raw EEG samples per second and a **Poor Signal** value: 0 means no noise was detected, 200 means the sensor is not touching the skin.

Studio also calculates or displays these ratios:

| Ratio | Formula |
|---|---|
| Theta / beta | Theta ÷ (low beta + high beta) |
| Theta / alpha | Theta ÷ (low alpha + high alpha) |
| Engagement Index | Beta ÷ (alpha + theta) |

The ratios are supporting information and play no part in the alert decision.

<a id="en-decision"></a>

## 🎯 Alert logic

![Five steps from EEG reading to break: measure, window, calibrate, monitor and decide](Images/decision-flow-en.png)

1. **Measure:** Only fresh data with a Poor Signal value of 0 is accepted. An open Bluetooth connection is not enough.
2. **Window:** Every 10 seconds, at least 8 valid band samples are required and averaged.
3. **Calibrate:** The first 18 valid windows produce a personal mean and standard deviation. Welford's algorithm does this without keeping all the data in memory.
4. **Monitor:** A Z-score is computed for all eight bands in every new window.
5. **Decide:** The largest absolute Z-score among theta, low alpha, high alpha and low beta is called **Core Max**. If it is at least 2.87 in two consecutive windows, an alert is raised.

```text
x = log10(1 + band power)
Z = (x − personal mean) / max(standard deviation, 0.05)
```

A positive or negative Z does not mean good or bad performance. It only shows whether a value is above or below the baseline. 2.87 is an experimental threshold chosen for this prototype.

### How is a tip chosen?

Studio checks the last measurement before the alert against these conditions, in order:

| Condition | Tip type |
|---|---|
| Z ≥ 2.87 in high beta and in at least one gamma band | Relax shoulders and posture |
| Z ≥ 2.87 in low or high alpha | Look into the distance |
| Z ≥ 2.87 in theta | Break the task into small steps |
| Any other deviation | General break |

<a id="en-results"></a>

## 📈 Live trial results

![Core Max in five selected windows. Only the first eyes-closed trial crosses the 2.87 threshold](Images/live-trial-en.png)

The same participant read, closed their eyes and watched a short video. Each bar is a single valid window, not an average of the activity.

- **Reading and video:** Core Max stayed between 1.19 and 1.76 in the selected windows. No alert was raised.
- **First eyes-closed trial:** The high alpha Z-score reached 3.2852. The device recorded two consecutive threshold crossings and raised an alert, and the tip was heard on the computer.
- **Repeat of the same trial:** Core Max was 0.68 and no alert was raised.

The results show that the chain works from measurement to spoken feedback. They do not show how accurately the system detects loss of attention.

### Lessons from development

| Topic | Observation |
|---|---|
| Memory | The first TLS attempt used about 46 KB and the device restarted when Bluetooth came up. BearSSL cut that to about 11.6 KB, and both connections ran together |
| Signal | In one recording the bands looked fresh while Poor Signal was 200. Both conditions are therefore checked together |
| Open issue | In one trial the screen stayed on break. The `n` command resumed the stream with calibration intact at 18/18. The same test logged a 2,308-byte allocation failure, but no link between the two events could be established |

<a id="en-hardware"></a>

## 🔌 Hardware

![Pin connections between the ESP32 and the ST7735 TFT display](Images/esp32-tft-wiring-en.png)

- ESP32 Dev Module. The code uses Bluetooth Classic (SPP), so ESP32 models that only support BLE will not work.
- NeuroSky MindWave Mobile 2
- 1.44-inch ST7735 TFT display, 128 × 128 pixels, SPI
- A computer with internet access and speakers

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

The display module has no MISO connection.

</details>

<a id="en-setup"></a>

## 🛠️ Setup

```bash
git clone https://github.com/MehmetErdemMorgul/SuddMind.git
cd SuddMind
```

### 1. EMQX Cloud

1. Create an EMQX Cloud deployment with TLS support and note the server address. The code uses port 8883.
2. Create two separate users, one for the ESP32 and one for Studio.
3. Download the CA certificate.

To restrict access, give each user only these permissions:

| User | Publish | Subscribe |
|---|---|---|
| ESP32 | `suddmind/{device_id}/telemetry` | `suddmind/{device_id}/feedback` |
| Studio | `suddmind/{device_id}/feedback` | `suddmind/{device_id}/telemetry` |

### 2. ESP32

Install the ESP32 board package and these libraries in the Arduino IDE:

- Adafruit GFX Library
- Adafruit ST7735 and ST7789 Library
- PubSubClient
- ESP_SSLClient

Fill in the fields in `Script/SuddMind/Secrets.h`. The placeholders and code comments are in Turkish:

| Field | Value |
|---|---|
| `WIFI_SSID` | Name of your 2.4 GHz Wi-Fi network |
| `WIFI_PASSWORD` | Wi-Fi password |
| `EEG_BT_ADDRESS` | MAC address of the headset, as `AA:BB:CC:DD:EE:FF` |
| `MQTT_HOST` | EMQX server address, without `mqtts://` or the port |
| `MQTT_USERNAME` | MQTT user created for the ESP32 |
| `MQTT_PASSWORD` | Password for that user |

The default `EEG_BT_PIN` value, `0000`, is the pairing key given in the NeuroSky protocol.

In `Script/SuddMind/Certificate.h`, replace the block containing `EMQX_SERTIFIKANIZI_GIRIN` ("enter your EMQX certificate") with the full CA certificate. Keep the `BEGIN` and `END` lines.

Upload the code, open the serial monitor at **115200 baud** and restart the board. Note the 16-character device ID in this line:

```text
Telemetry Topic: suddmind/<device_id>/telemetry
```

The ID is generated on first boot and kept in the board's permanent storage.

### 3. SuddMind Studio

Install the required packages with Python 3:

```bash
pip install "paho-mqtt>=2" matplotlib google-genai edge-tts pygame-ce
```

The interface uses Tkinter, which comes with the standard Python installer on Windows. The interface itself is in Turkish.

Fill in the fields at the top of `Script/SuddMindStudio/main.py`:

| Field | Value |
|---|---|
| `BROKER` | Same server address as `MQTT_HOST` |
| `ROOT_CA` | Same certificate as in `Certificate.h` |
| `USERNAME` | MQTT user created for Studio |
| `TOPIC` | Telemetry topic shown in the serial monitor |

The MQTT password and Gemini API key do not go in the code. Studio asks for them at startup. To skip the prompts, set environment variables in PowerShell:

```powershell
$env:SUDDMIND_MQTT_PASSWORD = "YOUR_MQTT_PASSWORD"
$env:GEMINI_API_KEY = "YOUR_GEMINI_API_KEY"
```

They only last for the current PowerShell window. Without a Gemini key, measurement and recording still work, but AI and voice tips are turned off.

<a id="en-usage"></a>

## 🎮 Usage

1. Switch on the headset and put it on. Make sure the forehead sensor and ear clip touch the skin.
2. Power the ESP32. Bluetooth starts once MQTT is connected, or after 45 seconds if it cannot connect.
3. Start Studio:

   ```bash
   cd Script/SuddMindStudio
   python main.py
   ```

4. Send `s` in the serial monitor to start a session.
5. Work normally until calibration reaches 18/18. This takes about 3 minutes with uninterrupted data.
6. After a break alert, send `n` to continue.
7. Send `e` to end the session. Keep Studio open until the report and study plan are ready.

### Serial commands

| Command | Action | Command | Action |
|---|---|---|---|
| `s` | Start session | `l` | Calibration and ML status |
| `a` | Manual break alert | `v` | Overall system status |
| `n` | Resume after a break | `h` | Memory status |
| `e` | End session | `t` | EEG parser test |
| `r` | Return to home screen | `f` | Feature extractor test |
| `b` | Bluetooth status | `m` | ML test |
| `g` | EEG status | `i` | ML integration test |
| `p` | Last measurement window | | |

`r` does not create a report. Send `e` first to get one.

<a id="en-mqtt"></a>

## 📡 MQTT messages

![Telemetry and feedback paths between the ESP32, EMQX Cloud and SuddMind Studio](Images/mqtt-links-en.png)

| Topic | Direction | Content |
|---|---|---|
| `suddmind/{device_id}/telemetry` | ESP32 → Studio | Bands, signal quality, calibration, scores and session state |
| `suddmind/{device_id}/feedback` | Studio → ESP32 | Session ID, alert count and a tip of up to 55 characters |

Topic names use lowercase `suddmind` with a double "d". Telemetry is normally sent once per second.

<a id="en-structure"></a>

## 🗂️ Project structure

| Location | Content |
|---|---|
| `Articles/` | Research papers behind the project and the NeuroSky protocol |
| `Images/` | Images used in this README |
| `Script/SuddMind/` | ESP32 firmware (Arduino) |
| `Script/SuddMindStudio/` | Desktop application (Python) |

<details>
<summary><strong>ESP32 firmware files</strong></summary>

| File | Role |
|---|---|
| `SuddMind.ino` | Main loop, serial commands and module coordination |
| `Secrets.h` | Wi-Fi, headset and MQTT details (**fill in**) |
| `Certificate.h` | EMQX CA certificate (**fill in**) |
| `Config.h` | Pins, display size and update intervals |
| `BluetoothManager` | Connects to the headset and queues incoming bytes |
| `EEGManager` | Parses ThinkGear packets and verifies checksums |
| `FeatureExtractor` | Averages the bands over 10-second windows |
| `MLManager` | Calibration, Z-scores and deviation decision |
| `SessionManager` | Session states: idle, active, break, finished |
| `WiFiManager`, `MQTTManager` | Network, telemetry and feedback |
| `DisplayManager` | TFT screens and scrolling tip |
| `EEGData.h`, `EEGTelemetry.h` | Shared data structures |

</details>

<details>
<summary><strong>SuddMind Studio files</strong></summary>

| File | Role |
|---|---|
| `main.py` | Interface, MQTT, charts, recording and session report (**fill in settings**) |
| `AIManager.py` | Picks the break type and asks Gemini for tips and plans |
| `VoiceManager.py` | Speaks the tip in Turkish with Edge TTS |
| `mqtt_config.json` | Old topic setting. The current code does not read it |
| `oturumlar/` | Session records and analyses |

</details>

<a id="en-privacy"></a>

## 🔒 Records and privacy

| File | Content |
|---|---|
| `oturumlar/Oturum N.json` | Session summary, measurements, events and statistics |
| `oturumlar/kayit_gunlugu/Oturum N.jsonl` | Log of incoming packets |
| `oturumlar/Oturum N - Analiz.txt` | Session report and study plan |

- EEG measurements pass through EMQX Cloud and are stored on the computer.
- Gemini receives a general tip or study-technique topic, not measurement values. That topic is based on the break type chosen from the measurement. Edge TTS only receives the text to be spoken.
- EEG recordings are personal data. Remove the `oturumlar/` folder before sharing the project.
- Never share filled-in copies of `Secrets.h` or `main.py`. The ESP32 serial log also contains the Wi-Fi name, IP addresses and device ID.

<a id="en-tests"></a>

## 🧪 Tests

To test the EEG evaluation logic without internet or an API key:

```bash
cd Script/SuddMindStudio
python AIManager.py --offline
```

Use `python VoiceManager.py` to try the voice output. It needs internet access. The on-device tests run with the `t`, `f`, `m` and `i` commands.

<a id="en-science"></a>

## 📚 Scientific background

The six papers and the NeuroSky protocol in `Articles/` inform how the project measures and interprets EEG. The folder also includes a Turkish translation of Li et al.

### What do the studies say about each band?

| Study | Theta | Alpha | Beta |
|---|---|---|---|
| **Tanaka 2012**, after a hard task | ↑ Midline | ↓ Posterior areas | ↓ Parietal area |
| **Trejo 2015**, during a long task | ↑ Frontal area | ↑ Parietal area | No clear effect |
| **Li 2020**, at rest (relative power) | ↑ Central area | Low alpha ↑, high alpha ↓ | Significant change in the temporal area |

Theta rises in all three studies. The direction of alpha varies with the task, the state of the eyes and the sub-band. SuddMind therefore tracks low and high alpha separately, considers deviation in both directions and never infers a mental state from a single band.

### Inside the studies

<details>
<summary><strong>Tanaka et al. (2012):</strong> The EEG trace of fatigue depends on the task</summary>

- **Method:** 18 healthy men performed 0-back and 2-back tasks on separate days, in four 30-minute blocks. EEG was recorded from 11 electrodes with eyes closed.
- **Finding:** Mental fatigue scores rose after both tasks (0-back: 15.2 → 50.9, 2-back: 13.2 → 47.0). EEG changed only after the harder 2-back task.
- **Ratios:** After 2-back, theta/beta rose from 1.89 to 2.26 at Fz and from 1.62 to 1.97 at Pz. Theta/alpha did not change.
- **Link to SuddMind:** EEG may not change even when a person feels tired, so no alert does not mean no fatigue. This study also converted power values to a logarithmic scale.

[Paper](https://doi.org/10.1186/1744-9081-8-48)

</details>

<details>
<summary><strong>Trejo et al. (2015):</strong> Personal models can track fatigue as it develops</summary>

- **Method:** Participants did mental arithmetic for up to 3 hours. Of the 22 who met the inclusion criteria, 16 were analyzed.
- **Finding:** Frontal theta power rose by 29% and parietal alpha power by 44%. Response time increased from 6.7 to 7.9 seconds, while accuracy did not change significantly.
- **Classification:** Personal models separated 13-second EEG segments with 91% to 100% accuracy in 14 people.
- **Timing:** The shift toward fatigue began at 15–30 minutes. Most people entered the fatigued region after about 60 minutes.
- **Link to SuddMind:** It shows the value of personalization. The authors also note that models can be unstable from day to day. SuddMind rebuilds the baseline in every session.

[Paper](https://doi.org/10.4236/psych.2015.65055)

</details>

<details>
<summary><strong>Li et al. (2020):</strong> Low and high alpha deserve separate treatment</summary>

- **Method:** 20 men solved 200 arithmetic problems in 100 minutes. The 19-channel EEG of 18 of them was studied at rest and during the task.
- **Finding:** At rest, relative low alpha (8–10 Hz) rose while high alpha (10–13 Hz) fell. During the task, the change in high alpha was not significant.
- **Metric:** Relative power was more sensitive than absolute power. Delta was not interpreted in detail because it overlaps with eye artifacts.
- **Link to SuddMind:** Low and high alpha get separate Z-scores, and delta is left out of the alert decision. Studio also stores relative band powers. NeuroSky's alpha limits are not identical to those in the paper.

[Paper](https://doi.org/10.1186/s12868-020-00569-1)

</details>

<details>
<summary><strong>Yang et al. (2026):</strong> Eyes open or closed changes the outcome</summary>

- **Method:** 14 students were measured with 8-channel EEG during an intense four-day design contest and again after recovery.
- **Sleep:** Average sleep fell from 390 to 191 minutes during the contest and rose to 479 minutes in the recovery period.

| Recording | Accuracy, fatigued vs. recovered |
|---|---:|
| Eyes closed | 90.37% |
| Eyes open | 86.54% |
| Both combined | 93.85% |

- **Relation to sleep:** The model's alertness score rose with sleep duration (rₛ = 0.494) and fell as sleepiness scores increased (rₛ = −0.358).
- **Link to SuddMind:** Eyes open and eyes closed are different measurement conditions. The eyes-closed alert in the live trial should be read with that in mind. The authors state that generalization to new people is limited.

[Paper](https://doi.org/10.31083/JIN49347)

</details>

<details>
<summary><strong>Aricò et al. (2016):</strong> Support that switches on past a personal threshold</summary>

- **Method:** The workload of 12 air traffic control students was estimated live from frontal theta and parietal alpha. The system was calibrated to each person with 3-minute easy and hard tasks.
- **Stability:** A 30-second moving average smoothed the score. Offline classification accuracy was 75 ± 10%.
- **Finding:** Support was triggered more often in hard segments (p = 0.04). EEG-based workload fell (p = 0.04) and performance improved (p = 0.045). The difference in self-reported workload was not significant (p = 0.068).
- **Link to SuddMind:** It follows a similar loop: personal calibration, a threshold and support when needed. SuddMind requires two consecutive windows to reduce momentary spikes.

[Paper](https://doi.org/10.3389/fnhum.2016.00539)

</details>

<details>
<summary><strong>Enriquez-Geppert et al. (2017):</strong> How should a feedback system be designed?</summary>

The review splits a neurofeedback system into five parts. In SuddMind they map to:

| Part | In SuddMind |
|---|---|
| Data acquisition | NeuroSky and `BluetoothManager` |
| Preprocessing | `EEGManager` and signal quality checks |
| Feature extraction | `FeatureExtractor` and `MLManager` |
| Feedback | TFT display and voice |
| Learner | The user |

SuddMind is still not neurofeedback training. The review cites a recommendation to keep the delay between brain activity and feedback within 250–350 milliseconds, while SuddMind waits for two 10-second windows and suggests a break. The advice on control groups, random assignment and artifact handling is useful for future experiments.

[Paper](https://doi.org/10.3389/fnhum.2017.00051)

</details>

<details>
<summary><strong>NeuroSky (2015):</strong> MindSet Communications Protocol</summary>

`EEGManager` parses packets according to this document. Each packet starts with two `0xAA` bytes, carries up to 169 bytes of data and ends with a checksum.

| Code | Data |
|---|---|
| `0x02` | Poor Signal |
| `0x04` | Attention |
| `0x05` | Meditation |
| `0x80` | Raw EEG, 16-bit |
| `0x83` | Eight band powers, 24 bytes |

Attention and Meditation are read but not used in the alert decision.

</details>

> The accuracy figures from these studies do not apply to SuddMind. They used multichannel EEG, different tasks and different methods.

<a id="en-limits"></a>

## 🧭 Limits and next step

- **Single channel:** The headset measures from the forehead. Eight bands do not mean eight brain regions, and the parietal or occipital findings in the papers cannot be tested directly with it.
- **Noise:** Blinks, muscle movement, weak contact and electrical noise affect the result. A Poor Signal value of 0 does not guarantee that all artifacts are gone.
- **Threshold:** 2.87 has not been validated on a labeled dataset.
- **Sample:** The live results come from one participant.

To measure accuracy, the tasks should be repeated with different participants, task start times should be recorded, and alerts should be compared with independent performance measures such as reading comprehension questions.

<a id="en-trouble"></a>

## 🩺 Troubleshooting

Device and Studio messages are in Turkish, so they are shown here as they appear.

| Symptom | What to check |
|---|---|
| `Gecersiz EEG adresi` (invalid EEG address) | `EEG_BT_ADDRESS` must look like `AA:BB:CC:DD:EE:FF` |
| "Sertifika yüklenemedi" in Studio (certificate not loaded) | Replace the `ROOT_CA` placeholder with the real certificate |
| TCP or TLS error on the ESP32 | `MQTT_HOST`, certificate and internet connection |
| MQTT connected but no data | Device ID in `TOPIC` and EMQX permissions |
| "Zayıf temas" (weak contact) or "Sinyal yok" (no signal) | Forehead sensor, ear clip and headset battery |
| Calibration does not progress | Poor Signal must be 0 and data must not be interrupted |
| Screen stuck on break, charts stopped | Send `n` in the serial monitor |
| Board restarts when Bluetooth starts | Check free memory with `h` |

<p align="right"><a href="#english">⬆ Back to top</a></p>

<br>

---

<br>

<a id="turkce"></a>

<p align="center">
  <img src="Images/hero-tr.svg" alt="SuddMind: Mola vaktini beyin dalgaların söylesin" width="100%">
</p>

<h1 align="center">🧠 SuddMind: Mola Vaktini Beyin Dalgaların Söylesin ⚡</h1>

<p align="center">
  <strong>Kişisel referansını öğrenen, sapmayı fark eden ve sana nefes aldıran EEG destekli çalışma arkadaşı.</strong>
</p>

<p align="center">
  <a href="#english">🇬🇧 English</a> &nbsp;•&nbsp; <strong>🇹🇷 Türkçe</strong>
</p>

<p align="center">
  <a href="#tr-nasil">Nasıl çalışır?</a> • <a href="#tr-bantlar">EEG bantları</a> • <a href="#tr-karar">Uyarı kararı</a> • <a href="#tr-sonuclar">Sonuçlar</a> • <a href="#tr-donanim">Donanım</a> • <a href="#tr-kurulum">Kurulum</a> • <a href="#tr-kullanim">Kullanım</a><br>
  <a href="#tr-mqtt">MQTT</a> • <a href="#tr-klasor">Klasörler</a> • <a href="#tr-gizlilik">Gizlilik</a> • <a href="#tr-testler">Testler</a> • <a href="#tr-bilim">Bilim</a> • <a href="#tr-sinirlar">Sınırlar</a> • <a href="#tr-sorun">Sorun giderme</a>
</p>

Bir kişi metin okurken ölçülen EEG değerleri, gözlerini kapattığında veya başka bir etkinliğe geçtiğinde ne kadar değişir? SuddMind bu soruyu incelemek için her oturumun başında kişiye özel bir referans oluşturur ve sonraki ölçümleri bununla karşılaştırır.

| | |
|---|---|
| 🎧 **Ölçüm** | Alından tek kanal, 8 EEG bandı |
| 🎯 **Kalibrasyon** | 18 geçerli pencere, en az 3 dakika |
| ⚙️ **Karar** | ESP32 üzerinde, art arda iki 10 saniyelik pencereyle |
| 💬 **Geri bildirim** | TFT ekranda kısa metin, bilgisayarda Türkçe ses |
| 📊 **Kayıt** | Her oturum için ayrı JSON dosyası ve analiz raporu |

> [!IMPORTANT]
> SuddMind tıbbi bir cihaz değildir. Bir uyarı yalnızca kişisel EEG referansından sapma olduğunu gösterir. Dikkat kaybını, yorgunluğu veya stresi tek başına kanıtlamaz.

<a id="tr-nasil"></a>

## 🚀 Nasıl çalışır?

![SuddMind sistem mimarisi: NeuroSky, ESP32, EMQX Cloud ve SuddMind Studio arasındaki veri akışı](Images/sistem-mimarisi.png)

1. **Başlık ölçer.** NeuroSky MindWave Mobile 2, bant güçlerini ve sinyal kalitesini Bluetooth ile ESP32'ye gönderir.
2. **ESP32 karar verir.** Paketleri doğrular, 10 saniyelik pencerelerde özetler ve kişisel referanstan sapmayı hesaplar.
3. **Studio gösterir ve kaydeder.** Ölçümler EMQX Cloud üzerinden bilgisayara ulaşır. Grafikler canlı çizilir, oturum diske yazılır.
4. **Öneri geri döner.** Uyarı gelince Studio, Gemini'den kısa bir öneri ister. Öneri bilgisayarda seslendirilir ve cihazın ekranında kayar.
5. **Oturum raporlanır.** Oturum bitince ölçüm özeti ve bir sonraki çalışma için plan hazırlanır.

Eşik hesabı cihazda yapıldığı için uyarı kararı Gemini'ye bağlı değildir. ESP32 ile bilgisayar farklı ağlarda da olabilir.

<a id="tr-bantlar"></a>

## 🌊 Ölçülen EEG bantları

NeuroSky başlığı saniyede yaklaşık bir kez sekiz bandın gücünü bildirir. Bant aralıkları NeuroSky iletişim protokolünden alınmıştır.

| Bant | Aralık | Uyarı kararında | Yorumlarken dikkat |
|---|---|:---:|---|
| Delta | 0,5 – 2,75 Hz | – | Göz kırpma ve göz hareketinden etkilenir |
| Teta | 3,5 – 6,75 Hz | ✓ | Zihinsel çaba, çalışma belleği ve uykululukla değişebilir |
| Alt alfa | 7,5 – 9,25 Hz | ✓ | Üst alfadan farklı yönde değişebilir |
| Üst alfa | 10 – 11,75 Hz | ✓ | Gözlerin açık veya kapalı olmasından etkilenir |
| Alt beta | 13 – 16,75 Hz | ✓ | Görev sırasındaki zihinsel etkinlikle değişebilir |
| Üst beta | 18 – 29,75 Hz | – | Kas etkinliğinden de etkilenebilir |
| Alt gama | 31 – 39,75 Hz | – | Kas kaynaklı gürültüye duyarlıdır |
| Orta gama | 41 – 49,75 Hz | – | Yüz, alın ve çene kaslarından etkilenebilir |

Bu değerlerin birimi yoktur. Yalnızca birbirleriyle ve kendi geçmişleriyle karşılaştırıldıklarında anlam taşırlar. Başlık ayrıca saniyede 512 ham EEG örneği ve bir **Poor Signal** değeri gönderir. Bu değer 0 ise gürültü saptanmamıştır, 200 ise sensör tene değmiyordur.

Studio bantlardan şu oranları da hesaplar veya gösterir:

| Oran | Hesap |
|---|---|
| Teta / beta | Teta ÷ (alt beta + üst beta) |
| Teta / alfa | Teta ÷ (alt alfa + üst alfa) |
| Engagement Index | Beta ÷ (alfa + teta) |

Oranlar yardımcı bilgidir ve uyarı kararına girmez.

<a id="tr-karar"></a>

## 🎯 Uyarı kararı

![EEG ölçümünden mola kararına giden beş adım: ölçüm, pencere, kalibrasyon, izleme ve karar](Images/karar-akisi.png)

1. **Ölçüm:** Yalnızca güncel ve Poor Signal değeri 0 olan veriler kabul edilir. Bluetooth bağlantısının açık olması tek başına yeterli değildir.
2. **Pencere:** Her 10 saniyede en az 8 geçerli bant örneği aranır ve ortalamaları alınır.
3. **Kalibrasyon:** İlk 18 geçerli pencereden kişisel ortalama ve standart sapma çıkarılır. Hesap, tüm veriyi bellekte tutmayan Welford algoritmasıyla yapılır.
4. **İzleme:** Her yeni pencerede sekiz bandın Z skoru hesaplanır.
5. **Karar:** Teta, alt alfa, üst alfa ve alt beta içindeki en büyük mutlak Z değerine **Core Max** denir. Core Max art arda iki pencerede en az 2,87 olursa uyarı verilir.

```text
x = log10(1 + bant gücü)
Z = (x − kişisel ortalama) / max(standart sapma, 0,05)
```

Z'nin artı veya eksi olması iyi ya da kötü performans anlamına gelmez. Yalnızca değerin referansın üstünde veya altında olduğunu gösterir. 2,87 bu prototip için seçilmiş deneysel bir eşiktir.

### Öneri nasıl seçilir?

Studio, uyarıdan hemen önceki ölçümde aşağıdaki koşulları sırayla dener:

| Koşul | Öneri türü |
|---|---|
| Üst beta ile gama bantlarından en az birinde Z ≥ 2,87 | Omuzları ve duruşu gevşetme |
| Alt veya üst alfada Z ≥ 2,87 | Uzağa bakma |
| Tetada Z ≥ 2,87 | Görevi küçük adımlara bölme |
| Diğer sapmalar | Genel mola |

<a id="tr-sonuclar"></a>

## 📈 Canlı deneme sonuçları

![Beş seçili pencerede Core Max değerleri. Yalnızca ilk göz kapatma denemesi 2,87 eşiğini aşıyor](Images/canli-deneme.png)

Aynı katılımcı okudu, gözlerini kapattı ve kısa video izledi. Her çubuk tek bir geçerli pencereyi gösterir, etkinliğin ortalaması değildir.

- **Okuma ve video** sırasında seçilen pencerelerde Core Max 1,19 ile 1,76 arasında kaldı, uyarı oluşmadı.
- **İlk göz kapatma** denemesinde üst alfa Z skoru 3,2852'ye ulaştı. Cihaz art arda iki eşik aşımı kaydedip uyarı verdi ve öneri bilgisayardan duyuldu.
- **Aynı denemenin tekrarında** Core Max 0,68 oldu ve uyarı oluşmadı.

Sonuçlar ölçümden sesli geri bildirime kadar olan akışın çalıştığını gösterir. Sistemin dikkat kaybını ne kadar doğru yakaladığını göstermez.

### Geliştirme sırasında öğrenilenler

| Konu | Gözlem |
|---|---|
| Bellek | İlk TLS denemesi yaklaşık 46 KB bellek kullandı ve Bluetooth başlarken cihaz yeniden başladı. BearSSL ile kullanım yaklaşık 11,6 KB'a indi, iki bağlantı birlikte çalıştı |
| Sinyal | Bir kayıtta bantlar güncel görünürken Poor Signal 200'dü. Bu yüzden iki koşul birlikte denetlenir |
| Açık konu | Bir denemede ekran molada kaldı. `n` komutuyla akış sürdü ve kalibrasyon 18/18 korundu. Aynı testte 2.308 baytlık bir bellek ayırma hatası da görüldü, ancak iki olay arasında ilişki kurulamadı |

<a id="tr-donanim"></a>

## 🔌 Donanım

![ESP32 ve ST7735 TFT ekran arasındaki pin bağlantıları](Images/esp32-tft-baglantisi.png)

- ESP32 Dev Module. Kod klasik Bluetooth (SPP) kullandığı için yalnızca BLE destekleyen ESP32 modelleri uygun değildir.
- NeuroSky MindWave Mobile 2
- 1,44 inç ST7735 TFT ekran, 128 × 128 piksel, SPI
- İnternete bağlı ve hoparlörlü bir bilgisayar

<details>
<summary><strong>Pin tablosu</strong></summary>

| ESP32 | TFT | Açıklama |
|---|---|---|
| 3V3 | VCC ve LED | Besleme ve arka aydınlatma. Tek çıkış ikiye ayrılır |
| GND | GND | Ortak toprak |
| GPIO 18 | SCK | SPI saat sinyali |
| GPIO 23 | SDA | SPI verisi (MOSI) |
| GPIO 14 | A0 | Veri / komut (DC) |
| GPIO 33 | RESET | Sıfırlama |
| GPIO 13 | CS | Çip seçimi |

Ekran modülünde MISO bağlantısı yoktur.

</details>

<a id="tr-kurulum"></a>

## 🛠️ Kurulum

```bash
git clone https://github.com/MehmetErdemMorgul/SuddMind.git
cd SuddMind
```

### 1. EMQX Cloud

1. TLS destekli bir EMQX Cloud dağıtımı oluştur ve sunucu adresini not al. Kod 8883 portunu kullanır.
2. ESP32 ve Studio için iki ayrı kullanıcı oluştur.
3. CA sertifikasını indir.

Yetkileri sınırlandırmak istersen her kullanıcıya gereken izinler şunlardır:

| Kullanıcı | Yayımlama | Abone olma |
|---|---|---|
| ESP32 | `suddmind/{cihaz_id}/telemetry` | `suddmind/{cihaz_id}/feedback` |
| Studio | `suddmind/{cihaz_id}/feedback` | `suddmind/{cihaz_id}/telemetry` |

### 2. ESP32

Arduino IDE'ye ESP32 kart paketini ve şu kütüphaneleri kur:

- Adafruit GFX Library
- Adafruit ST7735 and ST7789 Library
- PubSubClient
- ESP_SSLClient

`Script/SuddMind/Secrets.h` içindeki alanları doldur:

| Alan | Yazılacak değer |
|---|---|
| `WIFI_SSID` | 2,4 GHz WiFi ağının adı |
| `WIFI_PASSWORD` | WiFi şifresi |
| `EEG_BT_ADDRESS` | Başlığın MAC adresi. Biçim: `AA:BB:CC:DD:EE:FF` |
| `MQTT_HOST` | EMQX sunucu adresi. `mqtts://` ve port yazılmaz |
| `MQTT_USERNAME` | ESP32 için açılan MQTT kullanıcısı |
| `MQTT_PASSWORD` | Bu kullanıcının şifresi |

`EEG_BT_PIN` için varsayılan `0000` değeri NeuroSky protokolünde belirtilen eşleştirme kodudur.

`Script/SuddMind/Certificate.h` dosyasında `EMQX_SERTIFIKANIZI_GIRIN` yazan bloğun yerine CA sertifikasının tamamını yapıştır. `BEGIN` ve `END` satırları da kalmalıdır.

Kodu karta yükle, seri monitörü **115200 baud** hızında aç ve kartı yeniden başlat. Şu satırdaki 16 karakterlik cihaz kimliğini not al:

```text
Telemetry Topic: suddmind/<cihaz_kimliği>/telemetry
```

Kimlik ilk açılışta üretilir ve kartın kalıcı belleğinde saklanır.

### 3. SuddMind Studio

Python 3 ile gerekli paketleri kur:

```bash
pip install "paho-mqtt>=2" matplotlib google-genai edge-tts pygame-ce
```

Arayüz, Windows'taki standart Python kurulumuyla gelen Tkinter'ı kullanır.

`Script/SuddMindStudio/main.py` dosyasının başındaki alanları doldur:

| Alan | Yazılacak değer |
|---|---|
| `BROKER` | `MQTT_HOST` ile aynı sunucu adresi |
| `ROOT_CA` | `Certificate.h` ile aynı sertifika |
| `USERNAME` | Studio için açılan MQTT kullanıcısı |
| `TOPIC` | Seri monitörde görünen telemetri topic'i |

MQTT şifresi ve Gemini API anahtarı koda yazılmaz. Studio bunları açılışta sorar. Her seferinde sormaması için PowerShell'de ortam değişkeni tanımlayabilirsin:

```powershell
$env:SUDDMIND_MQTT_PASSWORD = "MQTT_SIFRENIZ"
$env:GEMINI_API_KEY = "GEMINI_API_ANAHTARINIZ"
```

Bu değerler yalnızca açık olan PowerShell penceresinde geçerlidir. Gemini anahtarı girilmezse ölçüm ve kayıt çalışmaya devam eder, ancak yapay zekâ ve ses önerileri kapanır.

<a id="tr-kullanim"></a>

## 🎮 Kullanım

1. Başlığı aç ve tak. Alın sensörünün ve kulak klipsinin tene temas ettiğinden emin ol.
2. ESP32'yi çalıştır. Bluetooth, MQTT bağlantısı kurulunca başlar. Bağlantı kurulamazsa 45 saniye sonra çevrimdışı olarak başlar.
3. Studio'yu başlat:

   ```bash
   cd Script/SuddMindStudio
   python main.py
   ```

4. Seri monitörden `s` göndererek oturumu başlat.
5. Kalibrasyon 18/18 olana kadar normal şekilde çalış. Kesintisiz veriyle yaklaşık 3 dakika sürer.
6. Mola uyarısından sonra `n` ile devam et.
7. Oturumu `e` ile bitir. Rapor ve çalışma planı hazırlanana kadar Studio'yu kapatma.

### Seri komutlar

| Komut | İşlev | Komut | İşlev |
|---|---|---|---|
| `s` | Oturumu başlat | `l` | Kalibrasyon ve ML durumu |
| `a` | Elle mola uyarısı | `v` | Genel sistem durumu |
| `n` | Moladan sonra devam et | `h` | Bellek durumu |
| `e` | Oturumu bitir | `t` | EEG çözümleyici testi |
| `r` | Ana ekrana dön | `f` | Öznitelik testi |
| `b` | Bluetooth durumu | `m` | ML testi |
| `g` | EEG durumu | `i` | ML entegrasyon testi |
| `p` | Son ölçüm penceresi | | |

`r` rapor oluşturmaz. Rapor için önce `e` gönder.

<a id="tr-mqtt"></a>

## 📡 MQTT mesajları

![ESP32, EMQX Cloud ve SuddMind Studio arasındaki telemetri ve geri bildirim yolları](Images/mqtt-baglantilari.png)

| Topic | Yön | İçerik |
|---|---|---|
| `suddmind/{cihaz_id}/telemetry` | ESP32 → Studio | Bantlar, sinyal kalitesi, kalibrasyon, skorlar ve oturum durumu |
| `suddmind/{cihaz_id}/feedback` | Studio → ESP32 | Oturum kimliği, uyarı sayısı ve en fazla 55 karakterlik öneri |

Topic adlarında `suddmind` çift "d" ile ve küçük harflerle yazılır. Telemetri normalde saniyede bir gönderilir.

<a id="tr-klasor"></a>

## 🗂️ Klasör yapısı

| Konum | İçerik |
|---|---|
| `Articles/` | Projenin dayandığı makaleler ve NeuroSky iletişim protokolü |
| `Images/` | Bu README'de kullanılan görseller |
| `Script/SuddMind/` | ESP32 kodu (Arduino) |
| `Script/SuddMindStudio/` | Masaüstü uygulaması (Python) |

<details>
<summary><strong>ESP32 kodunun dosyaları</strong></summary>

| Dosya | Görevi |
|---|---|
| `SuddMind.ino` | Ana döngü, seri komutlar ve modüllerin birlikte çalışması |
| `Secrets.h` | WiFi, başlık ve MQTT bilgileri (**doldurulmalı**) |
| `Certificate.h` | EMQX CA sertifikası (**doldurulmalı**) |
| `Config.h` | Pinler, ekran boyutu ve yenileme aralıkları |
| `BluetoothManager` | Başlığa bağlanır, gelen baytları kuyruğa alır |
| `EEGManager` | ThinkGear paketlerini çözer ve sağlama toplamını denetler |
| `FeatureExtractor` | 10 saniyelik pencerelerin bant ortalamalarını hesaplar |
| `MLManager` | Kalibrasyon, Z skoru ve sapma kararı |
| `SessionManager` | Oturum durumları: hazır, aktif, mola, bitti |
| `WiFiManager`, `MQTTManager` | Ağ bağlantısı, telemetri ve geri bildirim |
| `DisplayManager` | TFT ekranları ve kayan öneri metni |
| `EEGData.h`, `EEGTelemetry.h` | Ortak veri yapıları |

</details>

<details>
<summary><strong>SuddMind Studio dosyaları</strong></summary>

| Dosya | Görevi |
|---|---|
| `main.py` | Arayüz, MQTT, grafikler, kayıt ve oturum raporu (**ayarları doldurulmalı**) |
| `AIManager.py` | Mola türünü seçer, Gemini'den öneri ve plan ister |
| `VoiceManager.py` | Öneriyi Edge TTS ile Türkçe seslendirir |
| `mqtt_config.json` | Eski topic ayarı. Şu anki kod bu dosyayı okumaz |
| `oturumlar/` | Oturum kayıtları ve analizler |

</details>

<a id="tr-gizlilik"></a>

## 🔒 Kayıtlar ve gizlilik

| Dosya | İçerik |
|---|---|
| `oturumlar/Oturum N.json` | Oturum özeti, ölçümler, olaylar ve istatistikler |
| `oturumlar/kayit_gunlugu/Oturum N.jsonl` | Gelen paketlerin günlüğü |
| `oturumlar/Oturum N - Analiz.txt` | Oturum raporu ve çalışma planı |

- EEG ölçümleri EMQX Cloud üzerinden geçer ve bilgisayarda saklanır.
- Gemini'ye ölçüm değerleri değil, genel öneri veya çalışma tekniği konusu gönderilir. Bu konu, ölçümden seçilen mola türüne dayanır. Edge TTS'e yalnızca seslendirilecek metin gider.
- EEG kayıtları kişisel veridir. Projeyi paylaşmadan önce `oturumlar/` klasörünü çıkar.
- Doldurulmuş `Secrets.h` ve `main.py` dosyalarını paylaşma. ESP32'nin seri günlüğü de WiFi adını, IP adreslerini ve cihaz kimliğini içerir.

<a id="tr-testler"></a>

## 🧪 Testler

EEG değerlendirme mantığını internet ve API anahtarı olmadan sınamak için:

```bash
cd Script/SuddMindStudio
python AIManager.py --offline
```

Ses çıkışını `python VoiceManager.py` ile deneyebilirsin. Bu komut internet gerektirir. ESP32 üzerindeki testler `t`, `f`, `m` ve `i` komutlarıyla çalışır.

<a id="tr-bilim"></a>

## 📚 Bilimsel dayanak

`Articles/` klasöründeki altı çalışma ve NeuroSky protokolü, projenin ölçüm ve yorum yaklaşımına kaynaklık eder. Li ve ark. çalışmasının Türkçe çevirisi de klasördedir.

### Çalışmalar bantlar hakkında ne söylüyor?

| Çalışma | Teta | Alfa | Beta |
|---|---|---|---|
| **Tanaka 2012**, zor görevden sonra | ↑ Orta hatta | ↓ Arka bölgelerde | ↓ Parietal bölgede |
| **Trejo 2015**, uzun görev boyunca | ↑ Ön bölgede | ↑ Parietal bölgede | Belirgin etki görülmedi |
| **Li 2020**, dinlenmede (göreceli güç) | ↑ Santral bölgede | Alt alfa ↑, üst alfa ↓ | Temporal bölgede anlamlı değişim |

Teta üç çalışmada da artıyor. Alfanın yönü ise göreve, gözlerin durumuna ve alt banda göre değişiyor. SuddMind bu nedenle alt ve üst alfayı ayrı izler, sapmayı iki yönde de dikkate alır ve tek bir banttan zihinsel durum çıkarmaz.

### Çalışmaların ayrıntıları

<details>
<summary><strong>Tanaka ve ark. (2012):</strong> Yorgunluğun EEG'deki izi görevin türüne bağlı</summary>

- **Yöntem:** 18 sağlıklı erkek, farklı günlerde 0-back ve 2-back görevlerini 30 dakikalık dört blok hâlinde yaptı. EEG 11 elektrotla, gözler kapalıyken ölçüldü.
- **Bulgu:** Zihinsel yorgunluk puanı iki görevde de yükseldi (0-back: 15,2 → 50,9, 2-back: 13,2 → 47,0). EEG yalnızca zor olan 2-back görevinden sonra değişti.
- **Oranlar:** 2-back sonrasında teta/beta oranı Fz'de 1,89'dan 2,26'ya, Pz'de 1,62'den 1,97'ye çıktı. Teta/alfa oranı değişmedi.
- **SuddMind ile ilişkisi:** Kişi yorgun hissetse bile EEG değişmeyebilir. Uyarının olmaması yorgunluk olmadığı anlamına gelmez. Bu çalışmada da güç değerleri logaritmik ölçeğe çevrildi.

[Makale](https://doi.org/10.1186/1744-9081-8-48)

</details>

<details>
<summary><strong>Trejo ve ark. (2015):</strong> Kişiye özel modeller yorgunluğun gelişimini izleyebiliyor</summary>

- **Yöntem:** Katılımcılar en fazla 3 saat boyunca zihinsel aritmetik yaptı. Dahil edilme ölçütlerini karşılayan 22 kişiden 16'sı analiz edildi.
- **Bulgu:** Ön bölgede teta gücü %29, parietal bölgede alfa gücü %44 arttı. Yanıt süresi 6,7 saniyeden 7,9 saniyeye çıktı, doğruluk anlamlı biçimde değişmedi.
- **Sınıflandırma:** 13 saniyelik EEG parçaları, 14 kişide kişiye özel modellerle %91 ile %100 arasında doğrulukla ayrıldı.
- **Zaman:** Yorgunluğa kayış 15–30 dakikada başladı. Çoğu kişi yaklaşık 60 dakikadan sonra yorgun bölgesine geçti.
- **SuddMind ile ilişkisi:** Kişiselleştirmenin değerini gösterir. Yazarlar modellerin günden güne kararsız olabildiğini de belirtir. SuddMind referansı her oturumda yeniden oluşturur.

[Makale](https://doi.org/10.4236/psych.2015.65055)

</details>

<details>
<summary><strong>Li ve ark. (2020):</strong> Alt ve üst alfa ayrı değerlendirilmeli</summary>

- **Yöntem:** 20 erkek katılımcı 100 dakikada 200 aritmetik problemi çözdü. 18 kişinin 19 kanallı EEG kaydı dinlenme ve görev sırasında incelendi.
- **Bulgu:** Dinlenmede göreceli alt alfa (8–10 Hz) artarken üst alfa (10–13 Hz) azaldı. Görev sırasında üst alfadaki değişim anlamlı değildi.
- **Ölçüt:** Göreceli güç, mutlak güçten daha duyarlı bulundu. Delta, göz kaynaklı artefaktlarla çakıştığı için ayrıntılı yorumlanmadı.
- **SuddMind ile ilişkisi:** Alt ve üst alfa ayrı Z skorları alır, delta uyarı kararına girmez. Studio göreceli bant güçlerini de kaydeder. NeuroSky'ın alfa sınırları makaledekilerle birebir aynı değildir.

[Makale](https://doi.org/10.1186/s12868-020-00569-1)

</details>

<details>
<summary><strong>Yang ve ark. (2026):</strong> Gözlerin durumu sonucu etkiliyor</summary>

- **Yöntem:** 14 öğrenci dört günlük yoğun bir tasarım yarışması boyunca ve dinlendikten sonra 8 kanallı EEG ile ölçüldü.
- **Uyku:** Ortalama uyku süresi yarışma sırasında 390 dakikadan 191 dakikaya düştü, toparlanma döneminde 479 dakikaya çıktı.

| Kayıt | Yorgun ve dinlenmiş durumu ayırma doğruluğu |
|---|---:|
| Gözler kapalı | %90,37 |
| Gözler açık | %86,54 |
| İkisi birlikte | %93,85 |

- **Uykuyla ilişki:** Modelin uyanıklık skoru uyku süresiyle birlikte arttı (rₛ = 0,494), uykululuk puanı arttıkça azaldı (rₛ = −0,358).
- **SuddMind ile ilişkisi:** Gözlerin açık veya kapalı olması ayrı bir ölçüm koşuludur. Canlı denemedeki göz kapatma uyarısı da bu gözle okunmalıdır. Yazarlar modelin yeni kişilere genellenmesinin sınırlı olduğunu belirtir.

[Makale](https://doi.org/10.31083/JIN49347)

</details>

<details>
<summary><strong>Aricò ve ark. (2016):</strong> Kişisel eşik aşılınca devreye giren destek</summary>

- **Yöntem:** 12 hava trafik kontrol öğrencisinin iş yükü, ön bölgedeki teta ve parietal alfadan canlı hesaplandı. Sistem 3'er dakikalık kolay ve zor görevlerle her kişiye göre kalibre edildi.
- **Kararlılık:** Skor 30 saniyelik hareketli ortalamayla yumuşatıldı. Çevrimdışı sınıflandırma doğruluğu %75 ± 10'du.
- **Bulgu:** Destek zor bölümlerde daha sık açıldı (p = 0,04). EEG tabanlı iş yükü azaldı (p = 0,04), performans arttı (p = 0,045). Katılımcıların kendi bildirdiği iş yükündeki fark anlamlı değildi (p = 0,068).
- **SuddMind ile ilişkisi:** Benzer bir döngü kurar: kişisel kalibrasyon, eşik ve gerektiğinde devreye giren destek. SuddMind anlık sıçramaları azaltmak için art arda iki pencere arar.

[Makale](https://doi.org/10.3389/fnhum.2016.00539)

</details>

<details>
<summary><strong>Enriquez-Geppert ve ark. (2017):</strong> Geri bildirim sistemi nasıl tasarlanır?</summary>

Derleme, bir neurofeedback sistemini beş parçaya ayırır. SuddMind'daki karşılıkları şöyledir:

| Parça | SuddMind'daki karşılığı |
|---|---|
| Veri toplama | NeuroSky ve `BluetoothManager` |
| Ön işleme | `EEGManager` ve sinyal kalitesi denetimi |
| Öznitelik çıkarma | `FeatureExtractor` ve `MLManager` |
| Geri bildirim | TFT ekran ve ses |
| Öğrenen kişi | Kullanıcı |

SuddMind yine de bir neurofeedback eğitimi değildir. Derlemede beyin etkinliğiyle geri bildirim arasındaki gecikmenin 250–350 milisaniyeyi aşmaması yönünde bir öneri aktarılır. SuddMind ise iki 10 saniyelik pencere bekler ve mola önerir. Derlemenin kontrol grubu, rastgele atama ve artefakt denetimi önerileri sonraki deneyler için yol göstericidir.

[Makale](https://doi.org/10.3389/fnhum.2017.00051)

</details>

<details>
<summary><strong>NeuroSky (2015):</strong> MindSet iletişim protokolü</summary>

`EEGManager` paketleri bu belgeye göre çözer. Her paket iki `0xAA` baytıyla başlar, en fazla 169 baytlık veri taşır ve sağlama toplamıyla biter.

| Kod | Veri |
|---|---|
| `0x02` | Poor Signal |
| `0x04` | Attention |
| `0x05` | Meditation |
| `0x80` | Ham EEG, 16 bit |
| `0x83` | Sekiz bant gücü, 24 bayt |

Attention ve Meditation değerleri okunur, ancak uyarı kararında kullanılmaz.

</details>

> Bu çalışmaların doğruluk oranları SuddMind için geçerli değildir. Araştırmalar çok kanallı EEG, farklı görevler ve farklı yöntemler kullanır.

<a id="tr-sinirlar"></a>

## 🧭 Sınırlılıklar ve sonraki adım

- **Tek kanal:** Başlık alından ölçer. Sekiz bant, sekiz ayrı beyin bölgesi anlamına gelmez. Makalelerdeki parietal veya oksipital bulgular bu başlıkla doğrudan sınanamaz.
- **Gürültü:** Göz kırpma, kas hareketi, zayıf temas ve elektriksel gürültü sonucu etkiler. Poor Signal değerinin 0 olması bütün artefaktların temizlendiğini garanti etmez.
- **Eşik:** 2,87 değeri etiketli bir veri kümesinde doğrulanmamıştır.
- **Örneklem:** Canlı sonuçlar tek katılımcıya aittir.

Doğruluğu ölçmek için görevler farklı katılımcılarla tekrarlanmalı, görev başlangıçları kaydedilmeli ve uyarılar okuduğunu anlama soruları gibi bağımsız performans ölçümleriyle karşılaştırılmalıdır.

<a id="tr-sorun"></a>

## 🩺 Sorun giderme

| Belirti | Kontrol edilecekler |
|---|---|
| `Gecersiz EEG adresi` | `EEG_BT_ADDRESS` biçimi `AA:BB:CC:DD:EE:FF` olmalı |
| Studio'da "Sertifika yüklenemedi" | `ROOT_CA` içindeki yer tutucu gerçek sertifikayla değiştirilmeli |
| ESP32'de TCP veya TLS hatası | `MQTT_HOST`, sertifika ve internet bağlantısı |
| MQTT bağlı, veri gelmiyor | `TOPIC` içindeki cihaz kimliği ve EMQX izinleri |
| "Zayıf temas" veya "Sinyal yok" | Alın sensörü, kulak klipsi ve başlığın pili |
| Kalibrasyon ilerlemiyor | Poor Signal 0 olmalı ve veri kesilmemeli |
| Ekran molada kaldı, grafikler durdu | Seri monitörden `n` gönder |
| Bluetooth başlarken kart yeniden başlıyor | `h` ile boş belleği kontrol et |

<p align="right"><a href="#turkce">⬆ Türkçe bölümün başına dön</a> • <a href="#english">⬆ English</a></p>
