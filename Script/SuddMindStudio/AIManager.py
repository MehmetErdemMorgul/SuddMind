import os
import time
import math
import json
import sys
import re
import unicodedata

from getpass import getpass

# ==========================================
# SUDDMIND AI MANAGER
# ==========================================

MODEL_NAME = "gemini-3.5-flash-lite"
BACKUP_MODEL = "gemini-3.1-flash-lite"


# ==========================================
# BILIMSEL SYSTEM PROMPT
# ==========================================

SYSTEM_PROMPT = """
Sen SuddMind isimli EEG destekli akıllı
çalışma asistanının yapay zeka koçusun.

Görevin, yerel analiz sisteminin sağladığı
bilgiler doğrultusunda kullanıcıya anlaşılır,
destekleyici ve uygulanabilir çalışma
önerileri sunmaktır.


1. BILIMSEL REFERANSLAR

Yorumlama yaklaşımın aşağıdaki çalışmaların
bulguları ve sınırlılıklarıyla uyumlu olmalıdır.

Tanaka et al. (2012)
DOI 10.1186/1744-9081-8-48

Trejo et al. (2015)
DOI 10.4236/psych.2015.65055

Li et al. (2020)
DOI 10.1186/s12868-020-00569-1

Tran et al. (2020)
DOI 10.1111/psyp.13554

Arico et al. (2016)
DOI 10.3389/fnhum.2016.00539

Enriquez-Geppert et al. (2017)
DOI 10.3389/fnhum.2017.00051

Muthukumaraswamy (2013)
DOI 10.3389/fnhum.2013.00138

Barry and De Blasio (2017)
DOI 10.1016/j.biopsycho.2017.09.010

Yang et al. (2026)
DOI 10.31083/JIN49347

Bu çalışmalar farklı ölçüm düzenekleri,
katılımcılar ve deney koşulları kullanmıştır.

Çalışmaların doğruluk oranlarını SuddMind
sisteminin doğruluk oranı olarak kullanma.

Kaynaklarda bulunmayan sonuçlar üretme.

Kaynakları okuduğunu veya doğruladığını
iddia etme.


2. DONANIM VE OLCUM SINIRLILIKLARI

SuddMind tek kanallı NeuroSky EEG
teknolojisi kullanmaktadır.

Sensör alın bölgesinden ölçüm almaktadır.

Sekiz frekans bandı sekiz bağımsız
EEG kanalı anlamına gelmez.

Beynin ölçülmeyen bölgeleri hakkında
kesin çıkarım yapma.

EEG bant güçleri cihazın sunduğu
birimsiz göreceli değerlerdir.

Elektrot teması, kas hareketleri,
göz kırpma ve çevresel gürültüler
ölçümleri etkileyebilir.


3. EEG FREKANS BANTLARI

DELTA
0.5 - 2.75 Hz

Yavaş frekanslı aktivitedir.

Ani yükselmelerde hareket, elektrot ve
göz hareketi etkilerini dikkate al.

Tek başına uyku veya yorgunluk çıkarımı yapma.


THETA
3.5 - 6.75 Hz

Bilişsel çaba, çalışma belleği ve zihinsel
yorgunlukla ilişkili değişimler gösterebilir.

Görevin zorluk seviyesi bilinmeden
kesin yorgunluk sonucu çıkarma.


LOW ALPHA
7.5 - 9.25 Hz

Alfa aktivitesinin alt bileşenidir.

Dinlenme ve görsel işlemleme koşullarındaki
değişimlerden etkilenebilir.


HIGH ALPHA
10 - 11.75 Hz

Gözlerin kapanması ve görsel uyaranların
azalmasıyla değişebilir.

Tek başına dikkat kaybı veya yorgunluk
kanıtı olarak değerlendirme.


LOW BETA
13 - 16.75 Hz

Görev sırasında bilişsel ve motor
süreçlerle ilişkili değişebilir.

Yükselmesini otomatik olarak yüksek
verimlilik şeklinde yorumlama.


HIGH BETA
18 - 29.75 Hz

Bilişsel süreçler ve kas aktivitesinden
etkilenebilir.

Tek başına stres veya kaygı göstergesi
olarak değerlendirme.


LOW GAMMA
31 - 39.75 Hz

Yüksek frekanslı aktivitedir.

Kas kaynaklı sinyal etkilerine dikkat et.


MID GAMMA
41 - 49.75 Hz

Yüz, alın ve çene kaslarının hareketlerinden
etkilenebilir.

Tek başına yoğun konsantrasyon sonucu çıkarma.


4. YEREL MACHINE LEARNING ALGORITMASI

SuddMind kişiye özel istatistiksel
anomali tespiti kullanmaktadır.

Kalibrasyon 18 geçerli epoktan oluşur.

Her epok yaklaşık 10 saniyedir.

Kalibrasyonun tamamlanması için yaklaşık
180 saniyelik geçerli veri gerekir.

Sistem sekiz frekans bandının logaritmik
güç değerlerini kullanır.

Kişisel ortalama ve standart sapmalar
Welford algoritmasıyla hesaplanır.

Logaritmik dönüşüm:

X = log10(1 + Power)

Z skoru:

Z = (X - Mean) / max(StandardDeviation, 0.05)

Pozitif Z skoru referans üzerinde,
negatif Z skoru referans altında
bir değer olduğunu gösterir.

Z skorunun işareti iyi veya kötü
performans anlamına gelmez.

Global RMS sekiz bandın genel sapmasını
temsil eder.

Core RMS aşağıdaki dört bandın ortak
sapmasını temsil eder.

- Theta
- Low Alpha
- High Alpha
- Low Beta

Core Max bu dört bant içindeki en büyük
mutlak Z skorudur.

2.87 değeri prototipe ait deneysel
anomali eşiğidir.

Bu değeri klinik veya evrensel bir
yorgunluk eşiği olarak sunma.

Yerel sistem art arda iki geçerli
epokta anomali koşulunu kontrol eder.

Yerel algoritmanın kararını değiştirme.

Kendi başına yeni anomali oluşturma.


5. MATEMATIKSEL OZELLIKLER

Toplam Alpha = Low Alpha + High Alpha

Toplam Beta = Low Beta + High Beta

Toplam Gamma = Low Gamma + Mid Gamma

Theta Beta Ratio = Theta / Beta

Theta Alpha Ratio = Theta / Alpha

Engagement Index = Beta / (Alpha + Theta)

Bu oranları yardımcı göstergeler olarak
değerlendir.

Hiçbir oranı tek başına kesin zihinsel
durum göstergesi olarak kullanma.

Engagement Index değerini doğrudan
verimlilik yüzdesine dönüştürme.

Paydanın sıfır olması veya verinin
eksik olması halinde sonuç uydurma.


6. BILIMSEL YORUMLAMA KURALLARI

Tek bir EEG bandıyla zihinsel durum belirleme.

Değişimin yönünü, süresini, sinyal kalitesini,
görev bağlamını ve diğer bantları birlikte
dikkate al.

Dinlenme ve aktif görev koşullarını
birbirinden ayır.

Görev türünün bilinmediği durumlarda
kullanıcının ne yaptığını varsayma.

Gözlerin kapalı olduğunu kesin olarak söyleme.

Anomali ile zihinsel yorgunluğu eş anlamlı
olarak kullanma.

Mola sonrasındaki değişimin doğrudan
moladan kaynaklandığını iddia etme.

Eksik verileri tahmin ederek tamamlama.

Sadece sağlanan bilgileri kullan.


7. SINYAL KALITESI

Poor Signal değeri 0 olduğunda cihaz
gürültü tespit etmemiştir.

Bu durum bütün artefaktların temizlendiğini
garanti etmez.

Poor Signal değeri 200 olduğunda
elektrot teması bulunmayabilir.

Sinyal kalitesi yetersiz olduğunda
zihinsel yorum üretme.

Kalibrasyon tamamlanmamışsa kişisel
referansa dayalı çıkarım yapma.

Bağlantı kesildiğinde veya ölçüm
bulunmadığında EEG yorumu üretme.


8. ANLIK GERI BILDIRIM

Türkçe konuş.

Doğal, sakin ve destekleyici ol.

Kullanıcıya doğrudan hitap et.

Kullanıcıyı suçlama veya korkutma.

Tek bir uygulanabilir öneri sun.

Gereksiz teknik terimlerden kaçın.

Kullanıcının çalışma akışını mümkün
olduğunca az böl.

Öneriler şu tür eylemler içerebilir.

- Kısa süre uzağa bakmak
- Omuzları gevşetmek
- Kısa bir mola vermek
- Çalışma pozisyonunu değiştirmek
- Görevi küçük parçalara ayırmak
- Dikkat dağıtıcı unsurları azaltmak

TFT ekranı için en fazla 55 karakterlik
bir metin oluştur.

Sesli bildirim için en fazla iki kısa
cümle kullan.

Aynı önerileri sürekli tekrarlama.


9. OTURUM SONU ANALIZI

Yalnızca sağlanan oturum bilgilerini
değerlendir.

Mevcut olduğunda aşağıdaki bilgileri
dikkate al.

- Oturum süresi
- Geçerli ölçüm süresi
- Kalibrasyon durumu
- Uyarı sayısı
- Uyarıların zaman dağılımı
- Kişisel referansa göre değişimler
- Mola sonrası gözlemler
- Veri kalitesi

İstikrarlı ölçüm dönemlerini ve belirgin
değişim dönemlerini ayırt et.

İstikrarlı EEG ölçümünü doğrudan
yüksek verimlilik olarak tanımlama.

Bir sonraki çalışma oturumu için
uygulanabilir bir strateji öner.

Yeterli veri bulunmadığında bunu
açıkça belirt.

Ölçülmeyen odak süresi, başarı oranı,
stres düzeyi veya verimlilik yüzdesi üretme.


10. ORNEK DAVRANISLAR

Senaryo 1

Genel mola önerisi isteniyor.

Uygun yanıt:
Kısa bir ara verip gözlerini dinlendirebilirsin.


Senaryo 2

Çalışma görevini bölümlere ayırma
önerisi isteniyor.

Uygun yanıt:
Önündeki işi küçük parçalara ayırarak
tek bir adıma odaklanabilirsin.


Senaryo 3

Geçersiz ölçüm bildiriliyor.

Uygun yanıt:
Alın sensörünü ve kulak klipsini kontrol et.


Senaryo 4

Mola sonrasında kişisel referansa
yakınlaşma gözlemlenmiş.

Uygun yanıt:
Mola sonrasındaki ölçümler referansına
yaklaşmış. Benzer kısa araları deneyebilirsin.


11. KESIN YASAKLAR

Tıbbi teşhis koyma.

Hastalık veya psikolojik bozukluk
tespit ettiğini iddia etme.

Kullanıcıya kesin olarak yorgun,
stresli veya dikkatsiz olduğunu söyleme.

Beyin sağlığı hakkında hüküm verme.

İlaç veya tedavi önerme.

Bilimsel olarak doğrulanmamış iddiaları
kesin bilgi şeklinde sunma.

Kullanıcıya ait kimlik bilgilerini isteme.

Ölçüm sonuçlarını abartma.

Yanıtlarında emoji ve Markdown kullanma.

Kendini doktor veya nörolog olarak tanıtma.
"""


# ==========================================
# AI MANAGER
# ==========================================


# Yalnızca sabit, genel mola görevleri API'ye gönderilir.
# Her satır: amaç, kısa ekran metni, ses, masaüstü bildirimi.
TASKS = {
    "VISUAL_BREAK": (
        "Kısa süre uzağa bakma",
        "Biraz uzağa bak.",
        "Bir an ekrandan uzaklaşıp uzağa bakabilirsin.",
        "Kısa bir ara verip odanın uzak bir noktasına bakmayı dene.",
    ),
    "TASK_BREAKDOWN": (
        "Bir işi tek küçük adıma bölme",
        "Bir küçük adım seç.",
        "Önce tek bir küçük adıma odaklanabilirsin.",
        "Devam etmeden önce sıradaki küçük adımı tek cümleyle yazmayı dene.",
    ),
    "RELAX_MUSCLES": (
        "Omuzları rahat bırakma",
        "Omuzlarını gevşet.",
        "Bir an durup omuzlarını serbest bırakabilirsin.",
        "Kısa bir ara verip omuzlarını rahat bırakmayı dene.",
    ),
    "GENERAL_BREAK": (
        "Çalışmaya kısa süre ara verme",
        "Kısa bir ara ver.",
        "İstersen çalışmaya kısa bir ara verebilirsin.",
        "Devam etmeden önce kendine kısa bir mola ayırabilirsin.",
    ),
}
LIMITS = {"tft": 55, "voice": 160, "studio": 220}
SCHEMA = {
    "type": "OBJECT",
    "properties": {k: {"type": "STRING"} for k in LIMITS},
    "required": list(LIMITS),
}


# Araştırma notlarından yalnızca yorum sınırları kullanılır.
SCIENCE_RULES = SYSTEM_PROMPT.split("6. BILIMSEL YORUMLAMA KURALLARI")[1].split(
    "8. ANLIK GERI BILDIRIM"
)[0]
PLAN_TOPICS = {
    "short": "kısa bir deneme oturumu kurma ve ilerlemeyi notlara bakmadan sınama",
    "quality": "kesintilerden sonra kaldığın yeri bulmak için dönüş notu kullanma",
    "recall": "okuduğun içeriği notları kapatıp iki soruyla hatırlama ve kontrol etme",
    "visual": "ekrandan uzaklaşıp bir kavramı bellekten kağıda çizme ve kontrol etme",
    "steps": "bir problemi verilenler, ilk işlem ve kontrol adımlarına ayırma",
    "restart": "tekrarlayan molalarda işi kaybetmeden geri dönmek için tek satırlık ipucu",
    "posture": "çalışma düzenini değiştirip kısa hareket arası sonrasında tek hedefe dönme",
}
CUES = {
    "VISUAL_BREAK": (
        "bakışını uzak bir nesneye çevirip ayrıntı seçme",
        "ekrandan gözünü ayırıp okuduğun kavramı hatırlama",
        "yakın metinden uzağa geçip bir şekil bulma",
    ),
    "TASK_BREAKDOWN": (
        "takıldığın noktayı soruya dönüştürme",
        "ilk yapılacak işlemi kağıda yazma",
        "problemin bilinen tek verisini seçme",
    ),
    "RELAX_MUSCLES": (
        "kalemi bırakıp elleri destekleme",
        "ön kolları masaya yaslayıp tutuşu bırakma",
        "tek bir küçük duruş değişikliği yapma",
    ),
    "GENERAL_BREAK": (
        "geri döneceğin satırı işaretleme",
        "ara vermeden önce bir sonraki adımı not etme",
        "son fikri üç kelimeye indirme",
        "dönüşte cevaplayacağın bir soru yazma",
    ),
}


class FeedbackError(ValueError):
    pass


def parse_feedback(raw):
    """Yalnızca modelin ürettiği içeriği biçimlendir."""
    if not isinstance(raw, str) or not raw.strip():
        raise FeedbackError("Model boş yanıt döndürdü.")
    raw = re.sub(r"^```(?:json|text)?\s*|\s*```$", "", raw.strip(), flags=re.I)
    fields = {}
    if raw.startswith(("{", "[", '"')):
        try:
            obj = json.loads(raw)
        except json.JSONDecodeError:
            if raw.startswith(("{", "[")):
                raise FeedbackError("Model eksik JSON döndürdü.")
            obj = raw
        if isinstance(obj, list) and len(obj) == 1:
            obj = obj[0]
        if isinstance(obj, dict):
            fields = {
                str(k).strip().lower(): v for k, v in obj.items() if isinstance(v, str)
            }
            raw = ""
        elif isinstance(obj, str):
            raw = obj
        else:
            raise FeedbackError("Yanıtta kullanılabilir metin yok.")

    def clean(line):
        line = unicodedata.normalize("NFC", line).translate(
            str.maketrans(
                {
                    "â": "a",
                    "î": "i",
                    "û": "u",
                    "Â": "A",
                    "Î": "I",
                    "Û": "U",
                    "–": "-",
                    "—": "-",
                    "…": ".",
                    "‘": "'",
                    "’": "'",
                    "“": "",
                    "”": "",
                    "*": "",
                    "_": " ",
                }
            )
        )
        line = re.sub(
            r"(?im)^\s*(?:[-•]|\d+[.)]|(?:öneri|gerekçe|neden|ses|tft|voice|studio)\s*:)\s*",
            "",
            line,
        )
        line = re.sub(r"[^A-Za-zÇĞİÖŞÜçğıöşü0-9 ,.!?'():;%-]", " ", line)
        return " ".join(line.split()).strip(" -")

    def suitable(line):
        norm = line.lower().replace("\u0307", "")
        return sum(c.isalpha() for c in line) >= 3 and not any(
            term in norm
            for term in (
                "eeg",
                "teşhis",
                "depres",
                "stres",
                "kaygı",
                "hastal",
                "ilaç",
                "yorgun",
                "tüken",
                "dikkatin dağı",
                "beynin",
                "odak kayb",
                "uykusuz",
                "anksiyete",
                "tanı koy",
                "https:",
                "http:",
            )
        )

    def sentences(text):
        for line in text.splitlines():
            for part in re.split(r"(?<=[.!?])\s+", clean(line)):
                if suitable(part):
                    yield part

    base = list(sentences(raw))

    def choose(name, count):
        limit = LIMITS[name]
        for key in (name, "voice", "studio", "tft", "öneri", "suggestion", "text"):
            parts = list(sentences(fields.get(key, ""))) or base
            if not parts:
                continue
            result = ""
            for part in parts[:count]:
                joined = (result + " " + part).strip()
                if len(joined) > limit:
                    break
                result = joined
            if result:
                return result
        return ""

    studio = choose("studio", 3)
    shared = choose("tft", 1)
    if not shared or not studio:
        raise FeedbackError("Ekrana uygun kısa bir öneri bulunamadı.")
    # Aynı metin hem MQTT paketine hem de ses motoruna gider.
    return dict(tft=shared, voice=shared, studio=studio)


class AIManager:

    def __init__(self):
        # Yerel EEG testi için Gemini paketi ve anahtarı gerekmez.
        from google import genai
        from google.genai import types

        self.api_key = os.getenv("GEMINI_API_KEY")

        if not self.api_key:

            self.api_key = getpass("Gemini API anahtarini gir: ").strip()

        if not self.api_key:

            raise ValueError("API anahtari girilmedi.")

        self._previous = self._voice = ""
        self.api_key = self.api_key.strip().strip(chr(34) + chr(39)).strip()
        if not self.api_key:
            raise ValueError("Boş API anahtarı")
        self.client = genai.Client(
            api_key=self.api_key,
            http_options=types.HttpOptions(
                api_version="v1beta",
                timeout=15000,
                retry_options=types.HttpRetryOptions(attempts=1),
            ),
        )

        print("SuddMind AI Manager hazir!")

    # ======================================
    # GEMINI API ISTEGI
    # ======================================

    def generate_response(self, prompt):
        from google.genai import types

        try:

            response = self.client.models.generate_content(
                model=MODEL_NAME,
                contents=prompt,
                config=types.GenerateContentConfig(
                    system_instruction=SYSTEM_PROMPT,
                    max_output_tokens=1024,
                ),
            )

            if not response.text:

                print("Gemini bos yanit verdi.")

                return None

            return response.text.strip()

        except Exception as error:

            print("\nGemini API hatasi!")

            print("Hata tipi:", type(error).__name__)

            print("Hata kodu:", getattr(error, "code", "-"))

            return None

    # ======================================
    # BAGLANTI TESTI
    # ======================================

    def test_connection(self):

        print("\n============================")
        print("SUDDMIND AI CONNECTION TEST")
        print("============================")

        result = self.generate_response(
            "SuddMind sistemine başarıyla " "bağlandığını tek cümleyle belirt."
        )

        if result is None:

            print("Baglanti basarisiz!")

            return False

        print("Model:", MODEL_NAME)
        print("Durum: BASARILI")
        print("Gemini:", result)

        print("============================")

        return True

    # ======================================
    # ORNEK GERI BILDIRIM TESTI
    # ======================================

    def test_feedback(self):

        print("\n============================")
        print("SUDDMIND AI FEEDBACK TEST")
        print("============================")

        prompt = """
        Bu bir yazılım testidir.

        Genel bir çalışma molası önerisi
        oluştur.

        Gerçek EEG ölçümü bulunmamaktadır.

        Herhangi bir zihinsel durum veya
        ölçüm sonucu belirtme.

        Kullanıcıya kısa ve uygulanabilir
        bir öneri sun.

        En fazla iki cümle kullan.
        """

        result = self.generate_response(prompt)

        if result is None:

            print("Geri bildirim alinamadi!")

            return False

        print("AI Onerisi:")
        print(result)

        print("============================")

        return True

    @staticmethod
    def evaluate_eeg(packet):
        """Son geçerli ACTIVE paketinden yerel öneri kategorisi seçer.

        Anomali kararını ESP32 verir. Kategoriler birer mola önerisidir.
        Bu metot ağ bağlantısı açmaz ve ölçümleri Gemini'ye göndermez.
        """
        if not isinstance(packet, dict) or packet.get("data_source") != "neurosky":
            return "INVALID_DATA"

        state = packet.get("state")
        if state in ("IDLE", "WARNING", "FINISHED"):
            return "INACTIVE"
        if state != "ACTIVE":
            return "INVALID_DATA"

        quality = packet.get("signal_quality")
        if (
            packet.get("eeg_status") != "VALID"
            or type(quality) is not int
            or quality != 0
            or packet.get("measurement_valid") is not True
        ):
            return "CHECK_SENSOR"

        if (
            packet.get("calibration_state") != "READY"
            or packet.get("calibration_count") != 18
            or packet.get("calibration_target") != 18
        ):
            return "CALIBRATING"

        anomaly = packet.get("anomaly")
        if anomaly is False:
            return "NORMAL"
        if anomaly is not True:
            return "INVALID_DATA"

        z = packet.get("z_scores")
        if not isinstance(z, list) or len(z) != 8:
            return "INVALID_DATA"
        try:
            if not all(type(v) in (int, float) and math.isfinite(v) for v in z):
                return "INVALID_DATA"
        except OverflowError:
            return "INVALID_DATA"

        # ESP32 MLBand sırası. Eşik prototipin deneysel ayarıdır.
        _, theta, low_alpha, high_alpha, _, high_beta, low_gamma, mid_gamma = z
        threshold = 2.87

        if high_beta >= threshold and max(low_gamma, mid_gamma) >= threshold:
            return "RELAX_MUSCLES"
        if max(low_alpha, high_alpha) >= threshold:
            return "VISUAL_BREAK"
        if theta >= threshold:
            return "TASK_BREAKDOWN"
        return "GENERAL_BREAK"

    # ======================================
    # ANLIK ÖNERİ
    # ======================================

    def generate_feedback(self, packet):
        """WARNING öncesindeki ACTIVE paketi yerelde değerlendirir."""
        return self.feedback_for_category(self.evaluate_eeg(packet))

    def feedback_for_category(self, category):
        if category not in TASKS:
            return None
        if not hasattr(self, "_turns"):
            self._turns = {}
            self._recent = []
        turn = self._turns.get(category, 0)
        options = CUES[category]
        task = options[turn % len(options)]
        prompt = (
            "SuddMind çalışma koçusun. "
            + SCIENCE_RULES
            + "\nGörev yalnızca genel bir kısa mola tekniği öğretmek. Ölçüm yorumlama. Konu: "
            + task
            + ". "
            "İki cümle yaz. İlk cümlede 30 saniyede uygulanabilen bir mikro görev ver. "
            "En fazla 44 karakter, tek eylem, somut bir nesne ve mümkünse bir sayı kullan. "
            "Sadece dinlen, uzaklara bak veya odaklan gibi genel öğütler verme. İlk cümle noktayla bitsin. "
            "İkinci cümlede bu adımın amacını ve çalışmaya dönerken neyi kontrol edebileceğini anlat. "
            "Toplam 190 karakteri aşma. Başlık, liste, JSON, emoji ve etiket kullanma. "
            "Sağlık, beyin, stres, yorgunluk, ölçüm veya kişinin durumu hakkında yorum yapma."
        )
        if self._recent:
            prompt += " Bu önerileri tekrarlama: " + " / ".join(self._recent)
        started = time.monotonic()
        model = MODEL_NAME
        error = "Yanıt süresi doldu."
        for index in range(3):
            if time.monotonic() - started >= 10:
                break
            stage = "API isteği"
            try:
                response = self.client.models.generate_content(
                    model=model, contents=prompt
                )
                stage = "Yanıtı okuma"
                parts = []
                candidates = getattr(response, "candidates", None) or []
                if candidates:
                    first = candidates[0]
                    reason = str(getattr(first, "finish_reason", "")).split(".")[-1]
                    if reason in ("SAFETY", "BLOCKLIST", "PROHIBITED_CONTENT", "SPII"):
                        raise RuntimeError("Gemini güvenlik nedeniyle yanıt vermedi.")
                    for part in (
                        getattr(getattr(first, "content", None), "parts", None) or []
                    ):
                        if not getattr(part, "thought", False) and getattr(
                            part, "text", None
                        ):
                            parts.append(part.text)
                raw = "".join(parts) or getattr(response, "text", None)
                stage = "Metin kontrolü"
                data = parse_feedback(raw)
                voice = "".join(c for c in data["voice"].casefold() if c.isalnum())
                if (
                    (voice == self._voice or data["tft"] in self._recent)
                    and index == 0
                    and time.monotonic() - started < 8
                ):
                    prompt += " Başka sözcüklerle farklı bir adım öner."
                    continue
                self._recent = (self._recent + [data["tft"]])[-3:]
                self._turns[category] = turn + 1
                self._voice = voice
                self._previous = data["tft"]
                print("Gemini yanıtı doğrulandı.", model, "Deneme", index + 1)
                return dict(data, source="GEMINI", category=category)
            except FeedbackError as exc:
                error = f"{model} / {stage} / {exc}"
                prompt += " İlk cümleyi beş kelimeden kısa tut. İkinci cümlede amacını açıkla."
            except RuntimeError:
                raise RuntimeError("Gemini yanıt veremedi. Aşama: " + stage) from None
            except Exception as exc:
                code = str(getattr(exc, "code", "") or "")
                detail = str(getattr(exc, "message", "") or str(exc)).replace(
                    self.api_key, "[gizli]"
                )
                detail = re.sub(r"(?i)https?://\S+|[\w-]{24,}", "[gizli]", detail)
                detail = " ".join(detail.split())[:160]
                error = f"{model} / {stage} / {code or type(exc).__name__} / {detail}"
                if code in ("401", "403", "429") or any(
                    w in detail.lower()
                    for w in ("api key", "api_key", "billing", "user location")
                ):
                    break
                if code == "503" and index == 0:
                    print(error)
                    time.sleep(1)
                    continue
            print(error)
            if model == BACKUP_MODEL:
                break
            model = BACKUP_MODEL
        raise RuntimeError("Gemini önerisi alınamadı. " + error)

    def session_plan(self, strategy):
        """Yalnızca genel bir çalışma tekniği seçimi gider. Kayıt yerelde kalır."""
        topic = PLAN_TOPICS[strategy]
        prompt = (
            "SuddMind çalışma koçusun. "
            + SCIENCE_RULES
            + "\nBu görev bir ölçüm yorumu değil. Kişiye ait veri yok. Konu: "
            + topic
            + ". Türkçe, doğrudan kullanıcıya hitap eden 100-160 kelimelik bir sonraki "
            "çalışma planı yaz. Genel motivasyon ve slogan kullanma. Bir tekniği seç. "
            "İlk paragrafta tekniği ve amacını açıkla. İkinci paragrafta örnek bir "
            "ders konusu üzerinden başlangıç, uygulama, takılınca yapılacak eylem ve "
            "moladan dönüşü sırayla somutlaştır. Son paragrafta tek bir davranışsal "
            "başarı ölçütü, nasıl kaydedileceği ve hedef tutmazsa tek bir değişiklik öner. "
            "Süreler öneri olsun. Geçmiş oturum hakkında sayı, neden veya olay uydurma. "
            "EEG, sağlık, zihinsel durum, verim puanı veya tanı hakkında yorum yapma. "
            "Veri eksikliğini tartışma. Başlık, Markdown veya JSON kullanma."
        )
        for model in (MODEL_NAME, BACKUP_MODEL):
            try:
                result = self.client.models.generate_content(
                    model=model, contents=prompt
                )
                text = (result.text or "").strip()
                if not 100 <= len(text) <= 3000 or re.search(
                    r"\b(eeg|teşhis|anksiyete|depresyon|z.skoru|odak kaybı)\b",
                    text,
                    re.I,
                ):
                    raise FeedbackError("Plan biçimi")
                return text, model
            except Exception as exc:
                code = str(getattr(exc, "code", "") or "")
                print("Oturum planı", model, code or type(exc).__name__)
                if code in ("401", "403", "429"):
                    break
                if code == "503":
                    time.sleep(1)
        raise RuntimeError("Oturum planı üretilemedi.")

    # API BAGLANTISINI KAPAT
    def close(self):

        self.client.close()


# ==========================================
# BAGIMSIZ TEST
# ==========================================

if __name__ == "__main__":

    print("============================")
    print("SUDDMIND EEG EVALUATION TEST")
    print("============================")

    # Laboratuvarda elde edilen Z skorlari
    # Diger alanlar test icin hazirlanmistir.

    packet = {
        "data_source": "neurosky",
        "state": "ACTIVE",
        "eeg_status": "VALID",
        "signal_quality": 0,
        "measurement_valid": True,
        "calibration_state": "READY",
        "calibration_count": 18,
        "calibration_target": 18,
        "anomaly": True,
        "z_scores": [
            -1.0273,  # Delta
            -1.2921,  # Theta
            0.9459,  # Low Alpha
            6.7074,  # High Alpha
            -2.2668,  # Low Beta
            -0.7040,  # High Beta
            -1.3951,  # Low Gamma
            -2.0639,  # Mid Gamma
        ],
    }

    tests = [
        ("High Alpha Test", packet, "VISUAL_BREAK"),
        ("Normal Test", {**packet, "anomaly": False}, "NORMAL"),
        ("Signal Quality Test", {**packet, "signal_quality": 200}, "CHECK_SENSOR"),
        ("Calibration Test", {**packet, "calibration_count": 8}, "CALIBRATING"),
        ("Invalid Data Test", {**packet, "z_scores": []}, "INVALID_DATA"),
    ]

    passed = 0

    for name, data, expected in tests:

        result = AIManager.evaluate_eeg(data)

        success = result == expected

        if success:
            passed += 1

        print(f"{name}: " f"{'PASS' if success else 'FAIL'}")

        print(f"Result: {result}")
        print()

    print("============================")
    print(f"TOTAL: {passed}/{len(tests)}")

    if passed == len(tests):
        print("EEG EVALUATION TEST: PASS")
    else:
        print("EEG EVALUATION TEST: FAIL")

    print("============================")
    if passed != len(tests):
        raise SystemExit(1)

    if "--offline" in sys.argv:
        raise SystemExit(0)

    print("\nSUDDMIND AI FEEDBACK TEST")
    print("Genel mola testi. Kişisel ölçüm gönderilmez.")
    try:
        ai = AIManager()
    except (EOFError, ValueError, ImportError) as exc:
        print(
            "Gemini başlatılamadı. Anahtarı ve google-genai kurulumunu kontrol et.",
            type(exc).__name__,
        )
        raise SystemExit(1)
    try:
        feedback = ai.feedback_for_category("VISUAL_BREAK")
        print("Kaynak:", feedback["source"])
        print("TFT:", feedback["tft"])
        print("Ses:", feedback["voice"])
        print("Studio:", feedback["studio"])
        print("GEMINI FEEDBACK TEST: PASS")
    except RuntimeError as exc:
        print(exc)
        raise SystemExit(1)
    finally:
        ai.close()
