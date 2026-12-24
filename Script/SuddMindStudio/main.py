import asyncio
import threading
from AIManager import AIManager, TASKS
from VoiceManager import VoiceManager, pygame
import ssl
import os
import tkinter as tk
from tkinter import ttk, simpledialog, messagebox, scrolledtext
import json
import queue
import uuid
import re
import math
import time
from datetime import datetime, timezone, timedelta
from pathlib import Path
from collections import deque
import paho.mqtt.client as mqtt
from matplotlib.figure import Figure
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg

# ==========================================
# AYARLAR
# ==========================================
# EMQX Cloud panelindeki sunucu adresi (mqtts:// ve port olmadan)
BROKER = "EMQX_SUNUCU_ADRESINI_YAZIN"
PORT = 8883
# EMQX Cloud panelinden indirdiginiz CA sertifikasinin tamamini
# (BEGIN ve END satirlari dahil) asagidaki blogun yerine yapistirin.
ROOT_CA = """-----BEGIN CERTIFICATE-----
EMQX_SERTIFIKANIZI_GIRIN
-----END CERTIFICATE-----
"""
# EMQX Cloud'da Studio icin olusturulan kullanici adi
USERNAME = "STUDIO_MQTT_KULLANICI_ADINI_YAZIN"
# ESP32 acilisinda seri monitorde yazan 16 karakterlik cihaz kimligi
TOPIC = "suddmind/CIHAZ_KIMLIGINI_YAZIN/telemetry"
MAX_POINTS = 60
SESSION_DIR = Path(__file__).with_name("oturumlar")
TOPIC_RE = re.compile(r"suddmind/[0-9a-f]{16}/telemetry")
ID_RE = re.compile(r"[0-9a-f]{16}")

BG, CARD, TEXT, MUTED = "#202429", "#2B3036", "#E9E7E1", "#B4B8BB"
ACCENT, LILAC, PEACH = "#A2BFAF", "#B9AEC9", "#D8B39B"
CARD_TINTS = ("#34323D", "#2E3640", "#2C3936", "#30383A", "#3E3430", "#3B3138")
BANDS = {
    "delta": ("Delta", LILAC),
    "theta": ("Teta", "#A0B8CF"),
    "alpha": ("Alfa", ACCENT),
    "beta": ("Beta", PEACH),
    "gamma": ("Gama", "#CFA8B1"),
    "theta_beta": ("Teta / Beta", "#C1C4A2"),
}
SUBBANDS = {
    "alpha": ("low_alpha", "high_alpha"),
    "beta": ("low_beta", "high_beta"),
    "gamma": ("low_gamma", "mid_gamma"),
}
ORDER = [
    "delta",
    "theta",
    "low_alpha",
    "high_alpha",
    "low_beta",
    "high_beta",
    "low_gamma",
    "mid_gamma",
]
LABELS = [
    "Delta",
    "Teta",
    "Alt alfa",
    "Üst alfa",
    "Alt beta",
    "Üst beta",
    "Alt gama",
    "Orta gama",
]
STATES = {"IDLE": "Hazır", "ACTIVE": "Aktif", "WARNING": "Mola", "FINISHED": "Bitti"}
QUALITY = {
    "WAITING": "EEG bekleniyor",
    "VALID": "İyi temas",
    "STALE": "Veri gecikti",
    "NO_SIGNAL": "Sinyal yok",
    "POOR_SIGNAL": "Zayıf temas",
}
FEEDBACK_TOPIC = TOPIC.rsplit("/", 1)[0] + "/feedback"


def numeric(x):
    return type(x) in (int, float) and 0 <= x <= 1e12


def valid_packet(d):
    try:
        if (
            not isinstance(d, dict)
            or d["device"] != "SuddMind"
            or d["data_source"] != "neurosky"
        ):
            return False
        state, sid = d["state"], d["session_id"]
        if state not in STATES or (
            sid != "" if state == "IDLE" else not ID_RE.fullmatch(sid)
        ):
            return False
        for k in (
            "sequence",
            "duration_s",
            "warning_count",
            "calibration_count",
            "calibration_target",
        ):
            if type(d[k]) is not int or not 0 <= d[k] <= 0xFFFFFFFF:
                return False
        if (
            not 0 <= d["calibration_count"] <= d["calibration_target"] <= 255
            or not d["calibration_target"]
        ):
            return False
        if (
            d["calibration_state"] not in ("IDLE", "CALIBRATING", "READY")
            or d["eeg_status"] not in QUALITY
        ):
            return False
        q = d.get("signal_quality")
        if q is not None and (type(q) is not int or not 0 <= q <= 200):
            return False
        if d["measurement_valid"] is not (
            state == "ACTIVE" and d["eeg_status"] == "VALID" and q == 0
        ):
            return False
        score = d.get("anomaly_score")
        for k in (
            "anomaly_score",
            "global_rms",
            "core_rms",
            "theta_beta",
            "theta_alpha",
            "engagement_index",
        ):
            if d.get(k) is not None and not numeric(d[k]):
                return False
        if d.get("anomaly") is not None and type(d["anomaly"]) is not bool:
            return False
        if d.get("anomaly") and score is None:
            return False
        if score is not None and not (d["measurement_valid"] and calibrated(d)):
            return False
        z = d.get("z_scores")
        if z is not None and (
            not isinstance(z, list)
            or len(z) != 8
            or not all(
                v is None or (type(v) in (float, int) and -1e9 <= v <= 1e9) for v in z
            )
        ):
            return False
        if not d["measurement_valid"]:
            return d.get("bands") is None and d.get("subbands") is None
        return (
            all(
                type(d[k]) is int and 0 <= d[k] <= 0xFFFFFFFF
                for k in ("bands_sequence", "bands_timestamp_ms")
            )
            and all(numeric(d["bands"][k]) for k in BANDS if k != "theta_beta")
            and all(numeric(d["subbands"][k]) for k in ORDER[2:])
        )
    except (KeyError, TypeError, ValueError, OverflowError):
        return False


def calibrated(d):
    return (
        d["calibration_state"] == "READY"
        and d["calibration_count"] == d["calibration_target"]
    )


def make_record(d, number):
    now = datetime.now().astimezone()
    record = dict(
        d,
        schema_version=5,
        session_number=number,
        session_name=f"Oturum {number}",
        received_at_local=now.isoformat(timespec="milliseconds"),
        received_at_utc=now.astimezone(timezone.utc).isoformat(timespec="milliseconds"),
        clock=now.strftime("%H:%M:%S"),
        session_second=d["duration_s"],
        combined_bands=d.get("bands"),
        derived_features={},
    )
    if not d["measurement_valid"]:
        return record
    powers = {k: d["bands"][k] for k in BANDS if k != "theta_beta"}
    subs = d["subbands"]
    # Toplam bant gucu
    total = sum(powers.values())
    # Goreceli bant gucleri
    relative = {k: v / total if total > 0 else None for k, v in powers.items()}
    # Hesaplanan EEG ozellikleri
    features = {
        **{f"{k}_power": v for k, v in powers.items()},
        **subs,
        **{f"relative_{k}": v for k, v in relative.items()},
        "band_power_sum": total,
        "theta_beta": d.get("theta_beta"),
        "theta_alpha": powers["theta"] / powers["alpha"] if powers["alpha"] else None,
        "alpha_beta": powers["alpha"] / powers["beta"] if powers["beta"] else None,
        "engagement_index": (
            powers["beta"] / (powers["alpha"] + powers["theta"])
            if (powers["alpha"] + powers["theta"]) > 0
            else None
        ),
    }

    record["derived_features"] = features
    return record


class RunningStats:
    def __init__(self):
        self.n = 0
        self.mean = 0.0
        self.m2 = 0.0
        self.low = None
        self.high = None

    def add(self, x):
        if not numeric(x):
            return
        self.n += 1
        delta = x - self.mean
        self.mean += delta / self.n
        self.m2 += delta * (x - self.mean)
        self.low = x if self.low is None else min(self.low, x)
        self.high = x if self.high is None else max(self.high, x)

    def as_dict(self):
        return {
            "n": self.n,
            "mean": self.mean if self.n else None,
            "std_sample": (
                math.sqrt(max(0, self.m2 / (self.n - 1))) if self.n > 1 else None
            ),
            "min": self.low,
            "max": self.high,
        }


# ==========================================
# OTURUM KAYIT YONETICISI
# ==========================================
class SessionLog:
    EXPORT_INTERVAL = 10

    def __init__(self, sid):
        if not ID_RE.fullmatch(sid):
            raise ValueError("Gecersiz oturum")
        self.sid = sid
        SESSION_DIR.mkdir(parents=True, exist_ok=True)
        self.journal_dir = SESSION_DIR / "kayit_gunlugu"
        self.journal_dir.mkdir(exist_ok=True)
        self.number, self.path = self.find_path(sid)
        self.document_path = SESSION_DIR / f"Oturum {self.number}.json"
        self.recent = deque(maxlen=MAX_POINTS)
        self.stats = {}
        self.last_band = None
        self.unique = 0
        self.was_ready = False
        self.last_seq = -1
        self.finished = False
        self.count = 0
        self.first = None
        self.last = None
        self.last_export = 0.0
        # Eski oturumu tekrar yukle
        if self.path.exists():
            with self.path.open("r", encoding="utf-8") as f:
                for line in f:
                    try:
                        d = json.loads(line)
                    except ValueError:
                        continue
                    if (
                        valid_packet(d)
                        and d["session_id"] == sid
                        and d["sequence"] > self.last_seq
                        and not self.finished
                    ):
                        self.consume(d)
            if self.count:
                self.write_document()

    # ======================================
    # OTURUM NUMARASI
    # ======================================
    def find_path(self, sid):
        highest = 0
        for path in SESSION_DIR.glob("Oturum *.json"):
            match = re.fullmatch(r"Oturum (\d+)", path.stem)
            if match:
                highest = max(highest, int(match.group(1)))
        paths = list(SESSION_DIR.glob("Oturum *.jsonl"))
        paths += list(self.journal_dir.glob("Oturum *.jsonl"))
        for path in paths:
            match = re.fullmatch(r"Oturum (\d+)", path.stem)
            if not match:
                continue
            n = int(match.group(1))
            highest = max(highest, n)
            try:
                with path.open("r", encoding="utf-8") as f:
                    first = json.loads(next(f, ""))
                if isinstance(first, dict) and first.get("session_id") == sid:
                    return n, path
            except (OSError, ValueError):
                continue
        n = highest + 1
        return (n, self.journal_dir / f"Oturum {n}.jsonl")

    # ======================================
    # VERIYI ISLE
    # ======================================
    def consume(self, d):
        if self.first is None:
            self.first = d
        self.count += 1
        self.was_ready |= calibrated(d)
        if d["measurement_valid"]:
            self.last_band = (d["bands_sequence"], d["bands_timestamp_ms"])
            if d.get("unique_measurement"):
                self.unique += 1
                self.recent.append(d)
        else:
            self.recent.append(d)
        self.last_seq = d["sequence"]
        self.finished = d["state"] == "FINISHED"
        self.last = d
        if not d.get("unique_measurement"):
            return
        for name, value in d.get("derived_features", {}).items():
            self.stats.setdefault(name, RunningStats()).add(value)

    # ======================================
    # KAPSAMLI JSON RAPORU
    # ======================================
    def write_document(self):
        first_rx = self.first.get("received_at_local")
        last_rx = self.last.get("received_at_local")
        estimated_start = (
            datetime.fromisoformat(first_rx)
            - timedelta(seconds=self.first["duration_s"])
            if first_rx
            else None
        )

        measurements, events = [], []
        with self.path.open(encoding="utf-8") as f:
            for line in f:
                try:
                    d = json.loads(line)
                except ValueError:
                    continue
                if not valid_packet(d) or d["session_id"] != self.sid:
                    continue
                if d.get("unique_measurement"):
                    measurements.append(d)
                else:
                    events.append(
                        {
                            k: v
                            for k, v in d.items()
                            if k
                            not in (
                                "bands",
                                "subbands",
                                "combined_bands",
                                "derived_features",
                            )
                        }
                    )
        result = {
            "schema_version": 5,
            "session": {
                "name": f"Oturum {self.number}",
                "number": self.number,
                "id": self.sid,
                "device": self.first["device"],
                "data_source": self.first["data_source"],
                "units": self.first.get("units"),
                "start_date": (
                    estimated_start.strftime("%Y-%m-%d") if estimated_start else None
                ),
                "start_time": (
                    estimated_start.strftime("%H:%M:%S") if estimated_start else None
                ),
                "started_at_estimated": (
                    estimated_start.isoformat() if estimated_start else None
                ),
                "start_time_basis": "first_pc_received_at_minus_device_elapsed_seconds",
                "first_received_at": first_rx,
                "last_received_at": last_rx,
                "finished_at_observed": last_rx if self.finished else None,
                "elapsed_seconds": self.last["duration_s"],
                "state": self.last["state"],
                "finished": self.finished,
                "packet_count": self.count,
                "measurement_count": len(measurements),
                "calibration_completed": self.was_ready,
                "z_score_order": ORDER,
                "warning_count": self.last["warning_count"],
                "sampling": "unique valid NeuroSky bands only; status packets and repeats in events",
            },
            "measurements": measurements,
            "events": events,
            "statistics": {k: v.as_dict() for k, v in self.stats.items()},
        }
        # JSON dosyasini guvenli sekilde guncelle
        temporary = self.document_path.with_suffix(".tmp")
        temporary.write_text(
            json.dumps(result, indent=2, ensure_ascii=False, allow_nan=False),
            encoding="utf-8",
        )
        temporary.replace(self.document_path)
        self.last_export = time.monotonic()

    # ======================================
    # YENI MQTT PAKETI KAYDET
    # ======================================
    def append(self, packet):
        if self.finished or packet["sequence"] <= self.last_seq:
            return False
        record = make_record(packet, self.number)
        record["unique_measurement"] = (
            packet["measurement_valid"]
            and (packet["bands_sequence"], packet["bands_timestamp_ms"])
            != self.last_band
        )
        if not record["unique_measurement"]:
            record["derived_features"] = {}
        with self.path.open("a", encoding="utf-8") as f:
            f.write(json.dumps(record, ensure_ascii=False, allow_nan=False) + "\n")
        self.consume(record)
        if (
            self.count == 1
            or self.finished
            or time.monotonic() - self.last_export >= self.EXPORT_INTERVAL
        ):
            self.write_document()
        return True


# ==========================================
# SUDDMIND STUDIO
# ==========================================


def fmt(n):
    return "—" if n is None else f"{n:,.2f}".replace(",", " ").replace(".", ",")


def linked_warning(previous, current):
    if not (
        previous
        and previous["session_id"] == current["session_id"]
        and previous["state"] == "ACTIVE"
        and previous.get("anomaly") is True
        and current["sequence"] == previous["sequence"] + 1
        and 0 <= current["duration_s"] - previous["duration_s"] <= 2
    ):
        return None
    category = AIManager.evaluate_eeg(previous)
    return category if category in TASKS else None


def stamp(seconds):
    return f"{seconds//3600:02d}:{seconds//60%60:02d}:{seconds%60:02d}"


def summarize_session(document):
    from statistics import median
    from collections import Counter

    meta = document["session"]
    rows = sorted(
        document["measurements"] + document["events"], key=lambda p: p["sequence"]
    )
    active = [r for r in rows if r["state"] == "ACTIVE"]
    good = [r for r in active if r["measurement_valid"] and r.get("unique_measurement")]
    scored = [
        r
        for r in active
        if calibrated(r)
        and r["measurement_valid"]
        and numeric(r.get("anomaly_score"))
        and r.get("z_scores")
        and all(v is not None for v in r["z_scores"])
    ]
    ready = next((r for r in rows if calibrated(r)), None)
    bad = sum(not r["measurement_valid"] for r in active)
    counts = Counter(
        QUALITY[r["eeg_status"]] for r in active if not r["measurement_valid"]
    )
    lines = [
        f'{meta["name"]}   •   {stamp(meta["elapsed_seconds"])}   •   {meta["warning_count"]} uyarı',
        f"{len(good)} benzersiz geçerli bant ölçümü. {len(active)} aktif paketin {bad} tanesi ölçüme uygun değildi.",
    ]
    if counts:
        lines.append(" / ".join(f"{k} ({v})" for k, v in counts.items()))
    if rows and rows[0]["duration_s"] > 2:
        lines.append(
            "Studio oturum başladıktan sonra bağlandı. Rapor yalnızca alınan paketleri kapsar."
        )
    lines.append(
        "Kalibrasyon ilk kez "
        + stamp(ready["duration_s"])
        + " anında tamamlanmış göründü."
        if ready
        else "Tamamlanmış kalibrasyon gözlenmedi."
    )
    if not good:
        lines.append("Geçerli EEG ölçümü yok. Kişisel EEG değerlendirmesi yapılamaz.")
    elif not scored:
        lines.append("Kalibrasyon sonrası geçerli skor yok. Sapma yorumu yapılamaz.")
    else:
        peak = max(scored, key=lambda r: r["anomaly_score"])
        i = max((1, 2, 3, 4), key=lambda j: abs(peak["z_scores"][j]))
        lines.append(
            f'En büyük çekirdek sapma {stamp(peak["duration_s"])} anında görüldü. {LABELS[i]} Z = {peak["z_scores"][i]:+.2f}.'
        )
    pauses = []
    seen = set()
    pending = prev = None
    for r in rows:
        if r["state"] == "WARNING" and r["warning_count"] not in seen:
            seen.add(r["warning_count"])
            kind = linked_warning(prev, r)
            pending = dict(
                at=r["duration_s"],
                kind=kind,
                before=prev["anomaly_score"] if kind else None,
                after=None,
            )
            pauses.append(pending)
        elif pending and r["state"] == "ACTIVE":
            start = pending.setdefault("resume", r["duration_s"])
            if (
                not calibrated(r)
                or r["duration_s"] - start > 40
                or (prev and prev["sequence"] + 1 != r["sequence"])
            ):
                pending = None
            elif (
                r["measurement_valid"]
                and numeric(r.get("anomaly_score"))
                and r["duration_s"] - start >= 8
            ):
                pending["after"] = r["anomaly_score"]
                pending = None
        prev = r
    linked = [p for p in pauses if p["kind"]]
    pairs = [p for p in linked if p["after"] is not None]
    lines.append(
        f"{len(pauses)} ayrı mola kaydı görüldü. {len(linked)} tanesinin hemen öncesinde doğrulanmış sapma vardı."
    )
    if pairs:
        less = sum(p["after"] < p["before"] for p in pairs)
        lines.append(
            f"Karşılaştırılabilen {len(pairs)} molanın {less} tanesinde dönüş skoru daha düşüktü. Bu gözlem tek başına molanın etkisini göstermez."
        )
    if not good or not ready:
        strategy, why = (
            "short",
            "Ölçüm yetersiz. Sonraki denemede önce sinyal temasını ve 18/18 kalibrasyonu kontrol et. Plan genel amaçlıdır.",
        )
    elif bad > len(active) / 5:
        strategy, why = (
            "quality",
            "Aktif paketlerin beşte birinden fazlası kullanılamadı. Önce sensör temasını kontrol et. Öneri, kesinti sonrası işe dönüşü kolaylaştırmak için seçildi.",
        )
    elif len(linked) >= 2:
        strategy, why = (
            "restart",
            "Birden fazla sapma molası görüldü. Bir sonraki denemede moladan sonra kaldığın adımı bulmayı kolaylaştırmayı dene.",
        )
    elif linked:
        strategy = {
            "VISUAL_BREAK": "visual",
            "TASK_BREAKDOWN": "steps",
            "RELAX_MUSCLES": "posture",
        }.get(linked[0]["kind"], "restart")
        why = stamp(linked[0]["at"]) + " anındaki uyarı için " + {
            "visual": "görsel mola seçildi. Dönüşte ekrana bakmadan iki ana fikri yazmayı dene.",
            "steps": "görevi parçalara ayırma seçildi. Her soruda ilk işlemi ne kadar sürede seçtiğini not et.",
            "posture": "duruş molası seçildi. Pozisyonunu değiştirmeden önce dönüşte yapacağın ilk işlemi belirle.",
            "restart": "genel mola seçildi. Ara vermeden önce tek satırlık bir dönüş notu bırak.",
        }[strategy]
    else:
        strategy, why = (
            "recall",
            "EEG ile doğrulanmış mola yok. Öğrenmeyi ayrıca ölçmek için hatırlama alıştırması seçildi.",
        )
    if pairs:
        why += " Son karşılaştırmada skor " + f'{pairs[-1]["before"]:.2f} değerinden {pairs[-1]["after"]:.2f} değerine geçti. Sonraki denemede skoru düşürmeyi hedeflemek yerine, moladan sonra ilk adımı kaç saniyede attığını kaydet.'
    details = []
    for p in pauses:
        line = stamp(p["at"]) + "   "
        if not p["kind"]:
            line += "EEG tetikleyicisi doğrulanmadı."
        else:
            line += f'Çekirdek skor {p["before"]:.2f}'
            line += (
                f' → {p["after"]:.2f}'
                if p["after"] is not None
                else "   ·   Dönüş skoru yok."
            )
        details.append(line)
    if linked:
        details.append(
            "Dönüş skoru, devamdan sonraki 8–40 saniyede görülen ilk geçerli çekirdek skordur."
        )
    bands = []
    if good:
        n = min(30, len(good) // 2)
        compare = n >= 10
        bands.append(
            f"İlk ve son {n} ölçümün ortancası, cihaz biriminde."
            if compare
            else "Az veri olduğu için tüm ölçümlerin yalnızca ortancası gösterilir."
        )
        for i, k in enumerate(ORDER):
            vals = [r["bands" if i < 2 else "subbands"][k] for r in good]
            txt = f"{LABELS[i]}    "
            if compare:
                a, b = median(vals[:n]), median(vals[-n:])
                txt += f"{a:,.1f} → {b:,.1f}" + (
                    f"   ({100*(b/a-1):+.1f}%)" if a else ""
                )
            else:
                txt += f"{median(vals):,.1f}"
            bands.append(txt)
    sections = [("Oturum özeti", "\n".join(lines)), ("Bir sonraki deneme", why)]
    if details:
        sections.append(("Mola günlüğü", "\n".join(details)))
    if bands:
        sections.append(("Sekiz bant", "\n".join(bands)))
    sections.append(
        (
            "Yorum sınırı",
            "Skor kişisel referanstan sapmayı gösterir. Bant değişimlerinden dikkat kaybı, yorgunluk veya öğrenme başarısı belirlenemez.",
        )
    )
    return sections, strategy


class SuddMindStudio:
    def __init__(self, root):
        self.root = root
        self.events = queue.Queue(500)
        self.generation = 0
        self.client = self.log = self.last_rx = None
        self.topic = TOPIC
        self.packet_count = 0
        self.last_state = None
        self.last_warning = None
        self.invalid = False
        self.ai = None
        self.voice = VoiceManager()
        self.results = queue.SimpleQueue()
        self.current_job = None
        self.audio = None
        self.seen = deque(maxlen=256)
        self.reports = queue.SimpleQueue()
        self.report_jobs = set()
        self.report_views = {}
        self.ai_lock = threading.Lock()
        self.muted = False
        self.build_ui()
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.after(150, self.poll)
        root.after(300, self.start_studio)

    def build_ui(self):
        r = self.root
        r.title("SuddMind Studio   /   NeuroSky")
        r.configure(bg=BG)
        r.geometry(
            f"{min(1320,r.winfo_screenwidth()-40)}x{min(850,r.winfo_screenheight()-100)}"
        )
        r.minsize(940, 615)

        def row(bg=BG):
            w = tk.Frame(r, bg=bg)
            w.pack(fill="x", padx=18, pady=4)
            return w

        self.labels = []

        def label(parent, text, size=10, fg=TEXT, bold=False, side="left"):
            v = tk.StringVar(value=text)
            self.labels.append(v)
            tk.Label(
                parent,
                textvariable=v,
                bg=parent.cget("bg"),
                fg=fg,
                font=("Segoe UI", size, "bold" if bold else "normal"),
            ).pack(side=side, padx=7, pady=2)
            return v

        top = row()
        label(top, "SuddMind", 20, ACCENT, True)
        label(top, "STUDIO", 10, MUTED, True)
        self.status = label(top, "MQTT bekleniyor", 10)
        self.toggle = tk.Button(
            top,
            text="Bağlan",
            command=self.toggle_connection,
            relief="flat",
            bg=CARD,
            fg=TEXT,
            activebackground=ACCENT,
            padx=13,
            pady=6,
            cursor="hand2",
        )
        self.toggle.pack(side="right")
        self.mute_btn = tk.Button(
            top,
            text="Ses açık",
            command=self.toggle_voice,
            relief="flat",
            bg=CARD,
            fg=ACCENT,
            padx=12,
            pady=6,
        )
        self.mute_btn.pack(side="right", padx=6)
        self.preview_btn = tk.Button(
            top,
            text="Koçu dene",
            command=self.preview_coach,
            relief="flat",
            bg=CARD,
            fg=TEXT,
            padx=12,
            pady=6,
        )
        self.preview_btn.pack(side="right")
        cards = row()
        self.metrics = {}
        for i, k in enumerate(
            ("Oturum", "Süre", "Durum", "EEG sinyali", "Uyarı", "Sapma")
        ):
            frame = tk.Frame(cards, bg=CARD_TINTS[i])
            cards.columnconfigure(i, weight=1, uniform="cards")
            frame.grid(row=0, column=i, padx=2, sticky="nsew")
            label(frame, k, 10, MUTED, False, "top")
            self.metrics[k] = label(
                frame, "—", 12, PEACH if i == 4 else TEXT, True, "top"
            )
        bar = row(CARD)
        self.cal = label(bar, "Kalibrasyon bekleniyor", 11, LILAC, True)
        self.progress = tk.Canvas(
            bar, width=180, height=8, bg="#434850", highlightthickness=0
        )
        self.progress.pack(side="left", padx=8)
        self.fill = self.progress.create_rectangle(0, 0, 0, 8, fill=LILAC, outline="")
        self.score = label(bar, "Skor bekleniyor", 10, MUTED, False, "right")
        self.record = label(row(), "Oturum bekleniyor", 9, MUTED)
        footer = tk.Frame(r, bg=CARD)
        footer.pack(side="bottom", fill="x", padx=18, pady=(2, 12))
        label(footer, "Koç ve bildirimler", 11, ACCENT, True, "top")
        self.feed = scrolledtext.ScrolledText(
            footer,
            height=3,
            font=("Segoe UI", 10),
            bg=CARD,
            fg=TEXT,
            relief="flat",
            wrap="word",
            padx=10,
            state="disabled",
        )
        self.feed.pack(fill="x")
        self.notify(
            "Sistem",
            "Öneriler için Gemini, ses için Edge TTS kullanılır. EEG ölçümleri bu servislere iletilmez.",
        )
        self.fig = Figure(figsize=(10, 4), dpi=100, facecolor=BG)
        self.fig.subplots_adjust(
            left=0.074, right=0.98, bottom=0.1, top=0.89, hspace=0.88, wspace=0.18
        )
        self.axes = dict(zip(BANDS, self.fig.subplots(3, 2).flat))
        self.canvas = FigureCanvasTkAgg(self.fig, master=r)
        self.canvas.get_tk_widget().pack(fill="both", expand=True, padx=14, pady=2)
        self.draw()

    def notify(self, source, text):
        self.feed.configure(state="normal")
        self.feed.insert("end", f"{datetime.now():%H:%M:%S}    {source}    {text}\n")
        if int(self.feed.index("end").split(".")[0]) > 150:
            self.feed.delete("1.0", "10.0")
        self.feed.see("end")
        self.feed.configure(state="disabled")

    def clear_live(self):
        for v in self.metrics.values():
            v.set("—")
        self.cal.set("Kalibrasyon bekleniyor")
        self.progress.coords(self.fill, 0, 0, 0, 8)
        self.score.set("Skor bekleniyor")
        self.record.set("Güncel veri yok")
        self.draw()
        self.cancel_coach()

    def toggle_connection(self):
        if self.client is None:
            self.connect()
        else:
            self.disconnect()

    def connect(self):
        if self.client is not None:
            return
        self.generation += 1
        gen = self.generation
        topic = self.topic
        self.packet_count = 0
        self.last_rx = self.last_state = self.log = None
        self.clear_live()
        c = mqtt.Client(
            mqtt.CallbackAPIVersion.VERSION2,
            client_id=("SuddMindStudio-" + uuid.uuid4().hex[:12]),
            protocol=mqtt.MQTTv311,
        )
        try:
            ctx = ssl.create_default_context()
            ctx.load_verify_locations(cadata=ROOT_CA)
            ctx.minimum_version = ssl.TLSVersion.TLSv1_2
            c.tls_set_context(ctx)
        except (OSError, ValueError) as exc:
            self.status.set("Sertifika yüklenemedi")
            messagebox.showerror("TLS", str(exc), parent=self.root)
            return
        password = os.getenv("SUDDMIND_MQTT_PASSWORD") or simpledialog.askstring(
            "EMQX Cloud", f"{USERNAME} parolası:", show="*", parent=self.root
        )
        if not password:
            self.status.set("Bağlantı iptal edildi")
            return
        c.username_pw_set(USERNAME, password)
        self.client = c

        def emit(kind, value):
            try:
                self.events.put_nowait((gen, kind, value))
            except queue.Full:
                pass

        def on_connect(client, userdata, flags, reason, properties):
            if reason == 0:
                result, _ = client.subscribe(topic, qos=0)
                emit(
                    "status",
                    (
                        "Broker bağlı, abonelik bekleniyor..."
                        if result == mqtt.MQTT_ERR_SUCCESS
                        else "Abonelik hatasi"
                    ),
                )
            else:
                emit("status", f"Bağlantı hatasi: {reason}")

        def on_subscribe(client, userdata, mid, reasons, properties):
            ok = bool(reasons) and all(not r.is_failure for r in reasons)
            emit(
                "status",
                "MQTT bağlı | Veri bekleniyor" if ok else "Abonelik reddedildi",
            )

        def on_disconnect(client, userdata, flags, reason, properties):
            emit("offline", "Bağlantı kesildi, tekrar deneniyor...")

        def on_message(client, userdata, message):
            if message.retain or message.topic != topic or len(message.payload) > 4096:
                return
            try:
                d = json.loads(message.payload)
                if valid_packet(d):
                    emit("data", d)
                else:
                    emit("invalid", None)
            except (ValueError, RecursionError):
                emit("invalid", None)

        c.on_connect = on_connect
        c.on_subscribe = on_subscribe
        c.on_disconnect = on_disconnect
        c.on_connect_fail = lambda *_: emit(
            "status", "EMQX bağlantısı kurulamadı. Ağ ve TLS sertifikasını kontrol et."
        )
        c.on_message = on_message
        c.reconnect_delay_set(min_delay=1, max_delay=15)
        self.status.set("MQTT bağlanılıyor...")
        self.toggle.configure(text="Bağlantıyı kes")
        try:
            c.connect_async(BROKER, PORT, keepalive=30)
            c.loop_start()
        except Exception as error:
            self.disconnect()
            self.notify("Sistem", str(error))

    # ======================================
    # MQTT OLAY KUYRUGU
    # ======================================
    def poll(self):
        for _ in range(40):
            try:
                gen, kind, value = self.events.get_nowait()
            except queue.Empty:
                break
            if gen != self.generation:
                continue
            if kind == "offline":
                self.last_rx = None
                self.clear_live()
                self.status.set(value)
            elif kind == "status":
                self.status.set(value)
            elif kind == "invalid":
                if not self.invalid:
                    self.notify(
                        "MQTT", "Beklenmeyen paket biçimi. Bu paket kaydedilmedi."
                    )
                self.invalid = True
            else:
                self.invalid = False
                try:
                    self.update_data(value)
                except (OSError, ValueError, TypeError, KeyError) as exc:
                    self.record.set("Kayıt veya veri hatası")
                    self.notify("Sistem", str(exc))
        if self.last_rx is not None and time.monotonic() - self.last_rx > 8:
            self.last_rx = None
            self.clear_live()
            self.status.set("Veri akışı durdu · Yeni paket bekleniyor")
        self.process_coach()
        self.show_reports()
        self.root.after(150, self.poll)

    def update_data(self, d):
        self.last_rx = time.monotonic()
        self.packet_count += 1
        self.status.set(f"EMQX Cloud   •   {self.packet_count} paket")
        state = d["state"]
        sid = d["session_id"]
        if self.log and self.log.sid != sid:
            if self.log.count:
                self.log.write_document()
            self.log = None
            self.last_state = None
        if sid and not self.log:
            self.log = SessionLog(sid)
            self.notify("Kayıt", f"Oturum {self.log.number} açıldı.")
        before = self.log.last if self.log else None
        new_end = bool(self.log and not self.log.finished and state == "FINISHED")
        if self.log and not self.log.append(d):
            if self.log.last is None:
                return
            d = self.log.last
            state = d["state"]
        if self.current_job and self.current_job[0] == "live":
            if state != "WARNING" or self.current_job[1:3] != (sid, d["warning_count"]):
                self.cancel_coach()
        t = d["duration_s"]
        tag = f"Oturum {self.log.number}" if self.log else "—"
        q = d.get("signal_quality")
        values = (
            tag,
            f"{t//3600:02d}:{t//60%60:02d}:{t%60:02d}",
            STATES[state],
            QUALITY[d["eeg_status"]],
            str(d["warning_count"]),
            fmt(d.get("anomaly_score")),
        )
        for var, value in zip(self.metrics.values(), values):
            var.set(value)
        n, goal = d["calibration_count"], d["calibration_target"]
        self.progress.coords(self.fill, 0, 0, 180 * n / goal, 8)
        if state == "FINISHED":
            self.cal.set("Oturum tamamlandı")
        elif calibrated(d):
            self.cal.set(f"Kalibrasyon tamam  ·  {n}/{goal}")
            if not before or not calibrated(before):
                self.notify("ML", "Kalibrasyon tamam. Kişisel referans hazır.")
        elif d["calibration_state"] == "CALIBRATING":
            self.cal.set(f"Kalibrasyon  ·  {n}/{goal} geçerli epok")
        else:
            self.cal.set("Kalibrasyon bekleniyor")
        self.score.set(
            f"Poor Signal  {q if q is not None else '—'}     Çekirdek RMS  {fmt(d.get('core_rms'))}     Genel RMS  {fmt(d.get('global_rms'))}"
        )
        name = (
            f"{tag}.json   •   {self.log.unique} ölçüm"
            if self.log
            else "Oturum bekleniyor"
        )
        self.record.set(
            f"{name}     /     Son 60 sn    •    Kesikli çizgiler alt bantlar    •    NeuroSky göreli birimleri"
        )
        if state == "WARNING" and (
            self.last_state != "WARNING"
            or not before
            or before["warning_count"] != d["warning_count"]
        ):
            self.on_warning(d, before)
        elif state == "FINISHED" and self.last_state != "FINISHED":
            self.notify("Kayıt", f"{tag}.json kaydedildi. Süre {values[1]}.")
            if new_end and self.log.finished:
                self.begin_report(self.log)
        elif state == "ACTIVE" and self.last_state == "WARNING":
            self.notify("Oturum", "Ölçüme devam ediliyor.")
        redraw = (
            d["measurement_valid"]
            or self.last_state != state
            or self.last_state is None
            or (before and before["measurement_valid"])
            or (state == "ACTIVE" and self.log.unique)
        )
        self.last_state = state
        if redraw:
            self.draw(d)

    def begin_report(self, log):
        if log.sid in self.report_jobs:
            return
        self.report_jobs.add(log.sid)
        name = f"Oturum {log.number}"
        dest = log.document_path.with_name(name + " - Analiz.txt")
        self.notify(
            "Analiz", name + " değerlendiriliyor. Plan gelene kadar Studio açık kalsın."
        )
        ai = self.ai

        def worker():
            def publish(sections, final):
                text = "\n\n".join(h + "\n" + p for h, p in sections)
                tmp = dest.with_suffix(".txt.tmp")
                try:
                    tmp.write_text(text, encoding="utf-8-sig")
                    tmp.replace(dest)
                    status = f"{dest.name} kaydedildi."
                except OSError:
                    status = "Rapor diske yazılamadı. Pencereden kopyalayabilirsin."
                self.reports.put((log.sid, name, sections, status, final))

            try:
                doc = json.loads(log.document_path.read_text(encoding="utf-8"))
                if doc["session"]["id"] != log.sid or not doc["session"]["finished"]:
                    raise ValueError("Oturum uyuşmuyor")
                sections, strategy = summarize_session(doc)
                if ai:
                    publish(
                        sections[:2]
                        + [("Gemini", "Çalışma planı hazırlanıyor…")]
                        + sections[2:],
                        False,
                    )
                    try:
                        with self.ai_lock:
                            plan, model = ai.session_plan(strategy)
                        sections.insert(2, ("Gemini çalışma planı  ·  " + model, plan))
                    except Exception:
                        sections.insert(
                            2,
                            (
                                "Gemini",
                                "Plan alınamadı. Ölçüm özeti bilgisayarda hesaplandı.",
                            ),
                        )
                else:
                    sections.insert(
                        2,
                        ("Gemini", "API kapalı. Ölçüm özeti bilgisayarda hesaplandı."),
                    )
                publish(sections, True)
            except Exception as exc:
                self.reports.put(
                    (
                        log.sid,
                        name,
                        [],
                        f"Rapor hazırlanamadı ({type(exc).__name__}). Oturum JSON kaydını kontrol et.",
                        True,
                    )
                )

        threading.Thread(target=worker, daemon=True).start()

    def show_reports(self):
        while True:
            try:
                sid, name, sections, status, final = self.reports.get_nowait()
            except queue.Empty:
                return
            if final:
                self.notify("Analiz", status)
            if not sections:
                continue
            if sid not in self.report_views:
                window = tk.Toplevel(self.root)
                window.title("SuddMind   /   " + name)
                window.configure(bg=BG)
                window.geometry("750x620")
                tk.Label(
                    window,
                    text=name + "    •    Çalışma raporu",
                    bg=BG,
                    fg=ACCENT,
                    font=("Segoe UI", 16, "bold"),
                ).pack(anchor="w", padx=22, pady=14)
                box = scrolledtext.ScrolledText(
                    window,
                    bg=CARD,
                    fg=TEXT,
                    font=("Segoe UI", 11),
                    wrap="word",
                    padx=16,
                    pady=12,
                    relief="flat",
                    spacing3=5,
                )
                box.pack(fill="both", expand=True, padx=18, pady=(0, 16))
                box.tag_configure(
                    "title", foreground=PEACH, font=("Segoe UI", 12, "bold"), spacing1=9
                )
                self.report_views[sid] = box
            box = self.report_views[sid]
            if box.winfo_exists():
                box.configure(state="normal")
                box.delete("1.0", "end")
                for title, body in sections:
                    box.insert("end", title + "\n", "title")
                    box.insert("end", body + "\n\n")
                box.configure(state="disabled")
                box.yview_moveto(0)
            if final:
                self.report_views.pop(sid, None)

    def start_studio(self):
        # AIManager mevcut sürümünde anahtarı ortamdan alır.
        existing = os.environ.get("GEMINI_API_KEY")
        key = existing or simpledialog.askstring(
            "SuddMind • Gemini",
            "Gemini API anahtarı (iptal edersen koç kapanır)",
            show="*",
            parent=self.root,
        )
        if key and key.strip():
            try:
                if not existing:
                    os.environ["GEMINI_API_KEY"] = key.strip()
                self.ai = AIManager()
            except Exception as exc:
                self.notify("Koç", f"Gemini başlatılamadı ({type(exc).__name__}).")
            finally:
                if existing is None:
                    os.environ.pop("GEMINI_API_KEY", None)
                else:
                    os.environ["GEMINI_API_KEY"] = existing
        self.notify(
            "Koç",
            (
                "Gemini yapılandırıldı. İlk öneride bağlantı sınanacak."
                if self.ai
                else "Gemini kapalı. Sesli öneri verilmeyecek."
            ),
        )
        if self.client is None:
            self.connect()

    def stop_audio(self):
        if self.audio is not None:
            try:
                pygame.mixer.music.stop()
                pygame.mixer.music.unload()
            except pygame.error:
                pass
            self.audio.close()
            self.audio = None

    def cancel_coach(self):
        if self.current_job:
            self.current_job[3].set()
            self.current_job = None
        self.stop_audio()

    def toggle_voice(self):
        self.muted = not self.muted
        if self.muted:
            self.stop_audio()
        self.mute_btn.configure(text="Ses kapalı" if self.muted else "Ses açık")

    def preview_coach(self):
        if self.last_state == "WARNING" or self.current_job:
            self.notify("Test", "Önce mevcut önerinin veya molanın bitmesini bekle.")
            return
        self.notify(
            "Test", "Genel mola önerisi hazırlanıyor. Oturum kaydına eklenmeyecek."
        )
        self.start_coach("test", "", 0, "VISUAL_BREAK")

    def on_warning(self, d, before):
        sid, count = d["session_id"], d["warning_count"]
        if (sid, count) in self.seen:
            return
        self.seen.append((sid, count))
        if before and before["state"] == "WARNING" and before["warning_count"] == count:
            self.notify("Mola", "Mevcut mola devam ediyor.")
            return
        trigger = None
        category = "GENERAL_BREAK"
        candidate = linked_warning(before, d)
        if candidate:
            trigger = before
            category = candidate
        self.last_warning = (sid, count, trigger)
        if trigger:
            z = trigger["z_scores"]
            i = max((1, 2, 3, 4), key=lambda i: abs(z[i]))
            self.notify(
                "ML",
                f"{LABELS[i]} kişisel referansın {('üzerinde' if z[i] > 0 else 'altında')} (Z = {z[i]:+.2f}). "
                "Bu değişim tek başına dikkat kaybını göstermez.",
            )
        else:
            self.notify(
                "Mola",
                "Genel mola önerisi hazırlanıyor. Doğrulanmış EEG tetikleyicisi yok.",
            )
        self.start_coach("live", sid, count, category)

    def start_coach(self, mode, sid, count, category):
        self.cancel_coach()
        job = (mode, sid, count, threading.Event())
        self.current_job = job
        ai = self.ai

        def worker():
            try:
                if not ai:
                    raise RuntimeError(
                        "Gemini kapalı. Uygulamayı anahtarla yeniden aç."
                    )
                with self.ai_lock:
                    if job[3].is_set():
                        return
                    data = ai.feedback_for_category(category)
                if not data or data.get("source") != "GEMINI":
                    raise RuntimeError("Gemini yanıtı alınamadı.")
                if not job[3].is_set():
                    self.results.put((job, "text", data))
            except Exception as exc:
                if not job[3].is_set():
                    message = (
                        str(exc)
                        if isinstance(exc, RuntimeError)
                        else type(exc).__name__
                    )
                    self.results.put((job, "ai_error", message))

        threading.Thread(target=worker, daemon=True).start()

    def prepare_voice(self, job, text):
        # Yalnızca genel öneriyi seslendir. Ölçüm açıklaması bilgisayarda kalır.
        def worker():
            try:
                audio = asyncio.run(
                    asyncio.wait_for(self.voice._synthesize(text), timeout=15)
                )
                if job[3].is_set():
                    audio.close()
                else:
                    self.results.put((job, "audio", audio))
            except Exception as exc:
                self.results.put((job, "error", type(exc).__name__))

        threading.Thread(target=worker, daemon=True).start()

    def publish_tft(self, job, result):
        """Yalnızca halen açık olan mola için küçük bir MQTT mesajı gönder."""
        mode, sid, count, cancelled = job
        if mode != "live" or self.current_job is not job or cancelled.is_set():
            return
        last = self.log.last if self.log else None
        if (
            not last
            or last["state"] != "WARNING"
            or last["session_id"] != sid
            or last["warning_count"] != count
            or self.last_rx is None
            or time.monotonic() - self.last_rx > 8
        ):
            return

        # Cihaz, yerel öneriyi AI üretmiş gibi göstermemeli.
        if result.get("source") != "GEMINI":
            self.notify("TFT", "Cihazın standart mola mesajı korunuyor.")
            return
        text = result.get("tft")
        if (
            not isinstance(text, str)
            or not text.strip()
            or len(text) > 55
            or not text.isprintable()
            or len(text.encode("utf-8")) > 165
        ):
            self.notify("TFT", "Kısa öneri ekran biçimine uygun değil.")
            return
        payload = json.dumps(
            {"session_id": sid, "warning_count": count, "tft": text.strip()},
            ensure_ascii=False,
            separators=(",", ":"),
        ).encode("utf-8")
        try:
            if self.client is None or not self.client.is_connected():
                self.notify("TFT", "MQTT bağlantısı yok. Öneri gönderilmedi.")
                return
            info = self.client.publish(FEEDBACK_TOPIC, payload, qos=0, retain=False)
            if info.rc != mqtt.MQTT_ERR_SUCCESS:
                self.notify("TFT", f"MQTT gönderim hatası ({info.rc}).")
                return
            self.notify("TFT", "MQTT gönderim kuyruğunda · " + text.strip())
        except Exception as exc:
            self.notify("TFT", f"Öneri gönderilemedi ({type(exc).__name__}).")

    def process_coach(self):
        # Önce MQTT geçişleri işlenir. Eski mola yanıtları atılır.
        if self.audio is not None and not pygame.mixer.music.get_busy():
            self.stop_audio()
            if self.current_job and self.current_job[0] == "test":
                self.cancel_coach()
        while True:
            try:
                job, kind, result = self.results.get_nowait()
            except queue.Empty:
                return
            if job is not self.current_job or job[3].is_set():
                if kind == "audio":
                    result.close()
                continue
            if kind == "ai_error":
                self.notify("Gemini", result)
            elif kind == "text":
                source = "Gemini"
                if job[0] == "test":
                    source = "Test / " + source
                self.notify(source, result["studio"])
                self.publish_tft(job, result)
                if not self.muted:
                    self.prepare_voice(job, result["voice"])
                    continue
            elif kind == "audio":
                if not self.muted:
                    self.audio = result
                    try:
                        if not pygame.mixer.get_init():
                            pygame.mixer.init()
                        pygame.mixer.music.load(result, "mp3")
                        pygame.mixer.music.set_volume(self.voice.volume)
                        pygame.mixer.music.play()
                        continue
                    except Exception as exc:
                        self.stop_audio()
                        self.notify("Ses", f"Oynatılamadı ({type(exc).__name__}).")
                else:
                    result.close()
            elif kind == "error":
                self.notify(
                    "Ses", f"Ses üretilemedi ({result}). Yazılı öneri kullanılabilir."
                )
            if job[0] == "test":
                self.cancel_coach()

    def draw(self, d=None):
        rows = list(self.log.recent) if self.log and d else []
        end = d["duration_s"] if d else 0
        start = max(0, end - 60)
        rows = [p for p in rows if p["duration_s"] >= start]
        for key, (name, color) in BANDS.items():
            ax = self.axes[key]
            ax.clear()
            ax.set_facecolor(CARD)
            ax.tick_params(colors=MUTED, labelsize=8, length=0, pad=4)
            ax.yaxis.set_major_formatter(
                lambda val, _: (
                    f"{val/1e6:.2g}M"
                    if abs(val) >= 1e6
                    else f"{val/1e3:.3g}k" if abs(val) >= 1e3 else f"{val:.3g}"
                )
            )
            ax.yaxis.get_offset_text().set_color(MUTED)
            ax.yaxis.get_offset_text().set_fontsize(7)
            ax.locator_params(axis="y", nbins=3)
            for spine in ax.spines.values():
                spine.set_visible(False)
            ax.grid(color="#3B4046", linewidth=0.6)
            ax.set_xlim(start, max(60, end))
            keys = (key,) + SUBBANDS.get(key, ())

            def get(p, k):
                if not p or not p["measurement_valid"]:
                    return None
                if k == "theta_beta":
                    return p.get(k)
                return p["bands" if k in BANDS else "subbands"].get(k)

            for j, k in enumerate(keys):
                xs, ys = [], []
                for p in rows:
                    x = p["duration_s"]
                    if xs and x - xs[-1] > 2:
                        xs.append(x - 1)
                        ys.append(math.nan)
                    xs.append(x)
                    val = get(p, k)
                    ys.append(val if val is not None else math.nan)
                ax.plot(
                    xs,
                    ys,
                    color=(
                        (color, "#97ABBE", "#CFA8B1")[j]
                        if key != "gamma"
                        else (color, "#97ABBE", PEACH)[j]
                    ),
                    lw=1.8 if not j else 1,
                    ls=("-", "--", ":")[j],
                    marker=".",
                    ms=3,
                )
            ax.set_title(
                f"{name}   {fmt(get(d,key))}",
                loc="left",
                color=color,
                fontsize=10,
                fontweight="bold",
                pad=6,
            )
            if len(keys) > 1:

                def compact(k):
                    value = get(d, k)
                    return "—" if value is None else f"{value:,.0f}".replace(",", " ")

                sub = "   ".join(
                    f"{LABELS[ORDER.index(k)].split()[0]} {compact(k)}"
                    for k in keys[1:]
                )
                ax.set_title(sub, loc="right", fontsize=8, color=MUTED, pad=6)
            if not any(get(p, key) is not None for p in rows):
                ax.set_yticks([])
                ax.text(
                    0.5,
                    0.5,
                    "Ölçüm bekleniyor",
                    ha="center",
                    va="center",
                    transform=ax.transAxes,
                    color=MUTED,
                    fontsize=9,
                )
        self.canvas.draw_idle()

    def disconnect(self):
        if self.log is not None and self.log.count:
            try:
                self.log.write_document()
            except (OSError, ValueError):
                self.notify("Sistem", "Son JSON raporu kaydedilemedi.")
        self.generation += 1
        c = self.client
        self.client = None
        if c is not None:
            c.disconnect()
            c.loop_stop()
        self.last_rx = None
        self.clear_live()
        self.status.set("MQTT çevrimdışı")
        self.toggle.configure(text="Bağlan")

    # ======================================
    # UYGULAMAYI KAPAT
    # ======================================
    def close(self):
        self.disconnect()
        if self.ai and self.ai_lock.acquire(blocking=False):
            try:
                self.ai.close()
            finally:
                self.ai_lock.release()
        if pygame.mixer.get_init():
            pygame.mixer.quit()
        self.root.destroy()


# ==========================================
# MAIN
# ==========================================
if __name__ == "__main__":
    root = tk.Tk()
    SuddMindStudio(root)
    root.mainloop()
