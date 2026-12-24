<h1 align="center">SuddMind</h1>

<p align="center">
  <strong>EEG ile kişisel çalışma takibi</strong><br>
  Beyin dalgalarını kişinin kendi referansıyla karşılaştıran, belirgin sapmada mola öneren bir prototip.
</p>

<p align="center">
  <a href="#kurulum">Kurulum</a> ·
  <a href="#kullanım">Kullanım</a> ·
  <a href="#uyarı-kararı">Uyarı kararı</a> ·
  <a href="#canlı-deneme-sonuçları">Sonuçlar</a> ·
  <a href="#bilimsel-dayanak">Bilimsel dayanak</a>
</p>

![SuddMind sistem mimarisi: NeuroSky, ESP32, EMQX Cloud ve SuddMind Studio arasındaki veri akışı](Documentation/images/sistem-mimarisi.png)

Bir kişi metin okurken ölçülen EEG değerleri, gözlerini kapattığında veya başka bir etkinliğe geçtiğinde ne kadar değişir? SuddMind bu soruyu incelemek için her oturumun başında kişiye özel bir referans oluşturur ve sonraki ölçümleri bununla karşılaştırır.

| | |
|---|---|
| **Ölçüm** | Alından tek kanal, 8 EEG bandı |
| **Kalibrasyon** | 18 geçerli pencere, en az 3 dakika |
| **Karar** | ESP32 üzerinde, art arda iki 10 saniyelik pencereyle |
| **Geri bildirim** | TFT ekranda kısa metin, bilgisayarda Türkçe ses |
| **Kayıt** | Her oturum için ayrı JSON dosyası ve analiz raporu |

> [!IMPORTANT]
> SuddMind tıbbi bir cihaz değildir. Bir uyarı yalnızca kişisel EEG referansından sapma olduğunu gösterir. Dikkat kaybını, yorgunluğu veya stresi tek başına kanıtlamaz.

## İçindekiler

- [Nasıl çalışır?](#nasıl-çalışır)
- [Ölçülen EEG bantları](#ölçülen-eeg-bantları)
- [Uyarı kararı](#uyarı-kararı)
- [Canlı deneme sonuçları](#canlı-deneme-sonuçları)
- [Donanım](#donanım)
- [Kurulum](#kurulum)
- [Kullanım](#kullanım)
- [MQTT mesajları](#mqtt-mesajları)
- [Klasör yapısı](#klasör-yapısı)
- [Kayıtlar ve gizlilik](#kayıtlar-ve-gizlilik)
- [Testler](#testler)
- [Bilimsel dayanak](#bilimsel-dayanak)
- [Sınırlılıklar ve sonraki adım](#sınırlılıklar-ve-sonraki-adım)
- [Sorun giderme](#sorun-giderme)

## Nasıl çalışır?

1. **Başlık ölçer.** NeuroSky MindWave Mobile 2, bant güçlerini ve sinyal kalitesini Bluetooth ile ESP32'ye gönderir.
2. **ESP32 karar verir.** Paketleri doğrular, 10 saniyelik pencerelerde özetler ve kişisel referanstan sapmayı hesaplar.
3. **Studio gösterir ve kaydeder.** Ölçümler EMQX Cloud üzerinden bilgisayara ulaşır. Grafikler canlı çizilir, oturum diske yazılır.
4. **Öneri geri döner.** Uyarı gelince Studio, Gemini'den kısa bir öneri ister. Öneri bilgisayarda seslendirilir ve cihazın ekranında kayar.
5. **Oturum raporlanır.** Oturum bitince ölçüm özeti ve bir sonraki çalışma için plan hazırlanır.

Eşik hesabı cihazda yapıldığı için uyarı kararı Gemini'ye bağlı değildir. ESP32 ile bilgisayar farklı ağlarda da olabilir.

## Ölçülen EEG bantları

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

## Uyarı kararı

![EEG ölçümünden mola kararına giden beş adım: ölçüm, pencere, kalibrasyon, izleme ve karar](Documentation/images/karar-akisi.png)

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

## Canlı deneme sonuçları

![Beş seçili pencerede Core Max değerleri. Yalnızca ilk göz kapatma denemesi 2,87 eşiğini aşıyor](Documentation/images/canli-deneme.png)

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

## Donanım

![ESP32 ve ST7735 TFT ekran arasındaki pin bağlantıları](Documentation/images/esp32-tft-baglantisi.png)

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

## Kurulum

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

## Kullanım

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

## MQTT mesajları

![ESP32, EMQX Cloud ve SuddMind Studio arasındaki telemetri ve geri bildirim yolları](Documentation/images/mqtt-baglantilari.png)

| Topic | Yön | İçerik |
|---|---|---|
| `suddmind/{cihaz_id}/telemetry` | ESP32 → Studio | Bantlar, sinyal kalitesi, kalibrasyon, skorlar ve oturum durumu |
| `suddmind/{cihaz_id}/feedback` | Studio → ESP32 | Oturum kimliği, uyarı sayısı ve en fazla 55 karakterlik öneri |

Topic adlarında `suddmind` çift "d" ile ve küçük harflerle yazılır. Telemetri normalde saniyede bir gönderilir.

## Klasör yapısı

| Konum | İçerik |
|---|---|
| `Articles/` | Projenin dayandığı makaleler ve NeuroSky iletişim protokolü |
| `Documentation/` | Proje raporu ve teknik şemalar. README görselleri `images/` içindedir |
| `Script/SuddMind/` | ESP32 kodu (Arduino) |
| `Script/SuddMindStudio/` | Masaüstü uygulaması (Python) |

### ESP32 kodu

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

### SuddMind Studio

| Dosya | Görevi |
|---|---|
| `main.py` | Arayüz, MQTT, grafikler, kayıt ve oturum raporu (**ayarları doldurulmalı**) |
| `AIManager.py` | Mola türünü seçer, Gemini'den öneri ve plan ister |
| `VoiceManager.py` | Öneriyi Edge TTS ile Türkçe seslendirir |
| `mqtt_config.json` | Eski topic ayarı. Şu anki kod bu dosyayı okumaz |
| `oturumlar/` | Oturum kayıtları ve analizler |

## Kayıtlar ve gizlilik

| Dosya | İçerik |
|---|---|
| `oturumlar/Oturum N.json` | Oturum özeti, ölçümler, olaylar ve istatistikler |
| `oturumlar/kayit_gunlugu/Oturum N.jsonl` | Gelen paketlerin günlüğü |
| `oturumlar/Oturum N - Analiz.txt` | Oturum raporu ve çalışma planı |

- EEG ölçümleri EMQX Cloud üzerinden geçer ve bilgisayarda saklanır.
- Gemini'ye ölçüm değerleri değil, genel öneri veya çalışma tekniği konusu gönderilir. Bu konu, ölçümden seçilen mola türüne dayanır. Edge TTS'e yalnızca seslendirilecek metin gider.
- EEG kayıtları kişisel veridir. Projeyi paylaşmadan önce `oturumlar/` klasörünü çıkar.
- Doldurulmuş `Secrets.h` ve `main.py` dosyalarını paylaşma. ESP32'nin seri günlüğü de WiFi adını, IP adreslerini ve cihaz kimliğini içerir.

## Testler

EEG değerlendirme mantığını internet ve API anahtarı olmadan sınamak için:

```bash
cd Script/SuddMindStudio
python AIManager.py --offline
```

Ses çıkışını `python VoiceManager.py` ile deneyebilirsin. Bu komut internet gerektirir. ESP32 üzerindeki testler `t`, `f`, `m` ve `i` komutlarıyla çalışır.

## Bilimsel dayanak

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

## Sınırlılıklar ve sonraki adım

- **Tek kanal:** Başlık alından ölçer. Sekiz bant, sekiz ayrı beyin bölgesi anlamına gelmez. Makalelerdeki parietal veya oksipital bulgular bu başlıkla doğrudan sınanamaz.
- **Gürültü:** Göz kırpma, kas hareketi, zayıf temas ve elektriksel gürültü sonucu etkiler. Poor Signal değerinin 0 olması bütün artefaktların temizlendiğini garanti etmez.
- **Eşik:** 2,87 değeri etiketli bir veri kümesinde doğrulanmamıştır.
- **Örneklem:** Canlı sonuçlar tek katılımcıya aittir.

Doğruluğu ölçmek için görevler farklı katılımcılarla tekrarlanmalı, görev başlangıçları kaydedilmeli ve uyarılar okuduğunu anlama soruları gibi bağımsız performans ölçümleriyle karşılaştırılmalıdır.

## Sorun giderme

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
