<a id="top"></a>

<p align="center">
  <img src="Images/hero-tr.svg" alt="SuddMind kapağı: koyu lacivert zeminde sekiz pastel EEG dalgası ve Mola vaktini beyin dalgaların söylesin yazısı" width="100%">
</p>

<p align="center">
  <a href="README.md">English</a> | <strong>Türkçe</strong>
</p>

SuddMind, EEG tabanlı bir çalışma asistanı prototipidir. ESP32 tek kanallı bir başlıktan veri okur, her oturumun başında kişisel bir referans oluşturur ve bu referanstan süregelen sapmaları cihaz üzerinde bulur. Python ile yazılan masaüstü uygulaması oturumu kaydeder, her uyarı için ekranda ve sesli olarak kısa bir mola önerisi sunar.

> [!IMPORTANT]
> SuddMind bir prototiptir, tıbbi cihaz değildir. Uyarı, sinyalin kişisel EEG referansından uzaklaştığını gösterir. Dikkat kaybını, yorgunluğu, stresi veya herhangi bir sağlık durumunu kanıtlamaz.

<details open>
<summary><strong>İçindekiler</strong></summary>

| Proje | Mühendislik | Kullanım | Başvuru |
|---|---|---|---|
| [Genel bakış](#overview) | [Sistem mimarisi](#architecture) | [Kurulum](#installation) | [Güvenlik ve gizlilik](#security) |
| [Tanıtım](#showcase) | [Donanım](#hardware) | [Kullanım ve komutlar](#usage) | [Bilimsel arka plan](#science) |
| [Temel özellikler](#features) | [Ağ mimarisi](#network) | [MQTT iletişimi](#mqtt) | [Sınırlılıklar](#limitations) |
| [Cihaz arayüzü](#device) | [EEG sinyal işleme](#signal) | [Depo yapısı](#structure) | [Gelecek geliştirmeler](#future) |
| [SuddMind Studio](#studio) | [Kişisel kalibrasyon](#calibration) | [Test ve doğrulama](#testing) | [Dokümantasyon](#documentation) |
| [Deneysel sonuçlar](#results) | [Anomali tespiti](#anomaly) | | [Geliştirici](#author) |
| | [Yapay zekâ destekli geri bildirim](#ai) | | |
| | [Mühendislik zorlukları](#challenges) | | |

</details>

<a id="overview"></a>

## Projeye Genel Bakış

**Masa başında dört saat oturdun. Bunun kaç saati verimliydi?** SuddMind'ın çıkış noktası bu soru. Saat, masada geçen süreyi ölçer ama o sürenin nasıl geçtiğini söylemez.

Mevcut prototip yanıta giden ilk adımı gerçekleştirir: masa başı çalışmada kişinin EEG'sinin kendi referansından ne zaman uzaklaştığını ölçer. Verimli süreyi henüz tahmin etmez. Bunun için EEG'nin gerçek görev çıktısıyla karşılaştırılması gerekir ve bu hedef [gelecek geliştirmeler](#future) arasındadır.

| Bölüm | Ne yapar? | Nerede çalışır? |
|---|---|---|
| EEG ölçümü | Sekiz bant gücünü ve sinyal kalitesini okur | NeuroSky başlığı ve ESP32 |
| Matematiksel öznitelikler | 10 saniyelik pencerelerde bantların ortalamasını alır ve logaritmik dönüşüm uygular | ESP32 |
| İstatistiksel anomali tespiti | Her pencereyi kişisel referansla karşılaştırır | ESP32 |
| Üretken geri bildirim | Önceden belirlenmiş bir mola konusu için kısa öneri yazar | Gemini aracılığıyla SuddMind Studio |

Bu dört katman birbirinden ayrıdır. Gemini uyarı kararına katılmaz.

<a id="showcase"></a>

## Proje Tanıtımı

### SuddMind Studio

<table>
  <tr>
    <td width="50%"><img src="Images/Studio/SuddMind-01-Calibration.png" alt="Kalibrasyon sırasında SuddMind Studio: 18 geçerli epoktan 12'si tamamlanmış ve altı canlı EEG grafiği görünüyor" width="100%"></td>
    <td width="50%"><img src="Images/Studio/SuddMind-02-Monitoring.png" alt="İzleme sırasında SuddMind Studio: kalibrasyon tamamlanmış ve sapma skoru 1,19" width="100%"></td>
  </tr>
  <tr>
    <td><strong>Kalibrasyon.</strong> Kişisel referans oluşturuluyor: 18 epoktan 12'si.</td>
    <td><strong>İzleme.</strong> Her yeni pencere referansa göre puanlanıyor.</td>
  </tr>
  <tr>
    <td><img src="Images/Studio/SuddMind-03-Feedback.png" alt="Mola durumunda SuddMind Studio: sapma 3,29 ve bildirimlerde bir Gemini önerisi var" width="100%"></td>
    <td><img src="Images/Studio/SuddMind-04-Report.png" alt="SuddMind Studio oturum raporu: özet, mola günlüğü ve sekiz bant karşılaştırması" width="100%"></td>
  </tr>
  <tr>
    <td><strong>Geri bildirim.</strong> Süren sapma molayı başlatıyor ve öneri isteniyor.</td>
    <td><strong>Rapor.</strong> Oturum özet ve çalışma planıyla kapanıyor.</td>
  </tr>
</table>

*Temsili örnek verilerle hazırlanmış arayüz önizlemeleridir. Deneysel kanıt değildir, metinleri ve yerleşimi çalışan uygulamadan farklı olabilir. Kaydedilen gözlemler [Deneysel Sonuçlar](#results) bölümündedir.*

### Cihaz

<table>
  <tr>
    <td width="50%"><img src="Images/Device/SuddMind-TFT.png" alt="Dokuz TFT ekranı: karşılama, bağlanma, zayıf temas, kalibrasyon, hazır, izleme, mola, AI koçu ve oturum sonu" width="100%"></td>
    <td width="50%"><img src="Images/Device/SuddMind-Coach.gif" alt="İki çizgi arasında Türkçe önerinin kaydığı hareketli TFT mola ekranı" width="100%"></td>
  </tr>
  <tr>
    <td><strong>Ekran seti.</strong> 128 × 128 ekranın dokuz durumu.</td>
    <td><strong>Yapay zekâ geri bildirimi.</strong> Öneri mola boyunca kayar.</td>
  </tr>
</table>

*Örnek girdiler kullanılarak cihaz yazılımının ekran kodundan üretilmiştir. Fiziksel cihazın fotoğrafı değildir.*

<!-- TODO: Hazır olduğunda birleştirilmiş prototipin fotoğraflarını ekle. -->
<!-- TODO: Hazır olduğunda tanıtım videosunu ekle. -->

<a id="features"></a>

## Temel Özellikler

| Özellik | Uygulama |
|---|---|
| Kişisel referans | Her oturumun başında 18 geçerli pencere, önceden eğitilmiş model yok |
| Cihaz üzerinde karar | Z skorları, eşik ve ardışık pencere kuralı ESP32'de hesaplanır |
| Sinyal denetimi | Eskimiş veri, zayıf temas ve bozuk paketler reddedilir |
| Aynı anda iki kablosuz bağlantı | Başlık için Bluetooth Classic, bulut için TLS üzerinden Wi-Fi |
| Çift yönlü mesajlaşma | Telemetri bilgisayara gider, öneri TFT ekrana döner |
| Canlı görselleştirme | Son 60 saniyenin beş bant grafiği ve teta/beta oranı |
| Bağlama uygun geri bildirim | TFT'de ve Studio'da Türkçe metin, ayrıca sentezlenmiş ses |
| Oturum kayıtları | Her oturum için JSON belgesi, paket günlüğü ve metin raporu |

<a id="architecture"></a>

## Sistem Mimarisi

![Sistem mimarisi: NeuroSky ESP32'ye SPP ile bağlanır, ESP32 ile SuddMind Studio TLS üzerinden EMQX Cloud aracılığıyla haberleşir, Studio Gemini ve Edge TTS kullanır](Images/sistem-mimarisi.png)

1. Başlık, EEG paketlerini Bluetooth Classic SPP ile ESP32'ye gönderir.
2. ESP32 paketleri çözüp doğrular, öznitelikleri çıkarır ve sapmayı puanlar.
3. Telemetri normalde saniyede bir EMQX Cloud üzerinden SuddMind Studio'ya ulaşır.
4. Uyarı geldiğinde Studio öneri ister, seslendirir ve kısa hâlini cihaza gönderir.
5. Oturum bittiğinde Studio kaydı yazar ve raporu hazırlar.

| Katman | Kaynak kodda kullanılan teknolojiler |
|---|---|
| Cihaz yazılımı | Arduino üzerinde C++, FreeRTOS görevi ve kuyruğu, Adafruit GFX ve ST7735, Preferences |
| Bağlantı | BluetoothSerial, WiFi, PubSubClient, ESP_SSLClient (BearSSL) |
| Masaüstü | Python, Tkinter, Matplotlib, Paho MQTT, pygame |
| Dış servisler | EMQX Cloud, Google Gemini API, Edge TTS |

<a id="hardware"></a>

## Donanım Bileşenleri

| Bileşen | Görevi |
|---|---|
| ESP32 Dev Module | Veri toplama, sinyal işleme, karar, ekran ve ağ |
| NeuroSky MindWave Mobile 2 | Alından tek kanallı EEG |
| 1,44 inç ST7735 TFT | SPI ile sürülen 128 × 128 piksel durum ve geri bildirim ekranı |
| Hoparlörlü bilgisayar | SuddMind Studio'yu çalıştırır ve sesi çalar |

Başlık Bluetooth Classic kullanır. Yalnızca Bluetooth Low Energy destekleyen ESP32 modelleri uyumlu değildir.

![ESP32 Dev Module ile ST7735 TFT ekran arasındaki kablo bağlantıları](Images/esp32-tft-baglantisi.png)

<details>
<summary><strong>Pin tablosu</strong></summary>

| ESP32 | TFT | Görevi |
|---|---|---|
| 3V3 | VCC ve LED | Tek çıkıştan ayrılan besleme ve arka aydınlatma |
| GND | GND | Ortak toprak |
| GPIO 18 | SCK | SPI saat sinyali |
| GPIO 23 | SDA | SPI verisi (MOSI) |
| GPIO 14 | A0 | Veri / komut (DC) |
| GPIO 33 | RESET | Sıfırlama |
| GPIO 13 | CS | Çip seçimi |

`Config.h` MISO için GPIO 19'u da tanımlar, ancak bu ekran modülünde MISO bağlantısı yoktur. Aynı dosyadaki I2S ses pinleri mevcut yazılımda kullanılmaz.

</details>

<a id="device"></a>

## Cihaz Arayüzü

Cihaz yazılımı ekranı oturum durumuna ve sinyal kalitesine göre seçer. Üst çubuktaki üç simge Wi-Fi, Bluetooth ve MQTT durumunu gösterir.

| Ekran | Ne zaman görünür? |
|---|---|
| Karşılama | Etkin oturum yokken |
| EEG bekleniyor | Başlık bağlı değilken veya veri gelmemişken |
| Sinyal uyarısı | Temas zayıfken, sinyal yokken veya veri eskimişken |
| Kalibrasyon | 18 geçerli pencere tamamlanmamışken |
| Hazır | Kalibrasyon bittiğinde, en fazla üç saniye |
| İzleme | Oturum süresi, teta/beta oranı ve sapma skoruyla birlikte |
| Mola | Uyarı etkinken; öneri gelirse yapay zekâ metnini gösterir |
| Bitti | Oturum süresi ve uyarı sayısıyla birlikte |

Ekran iki satırlık şeritler hâlinde çizilir ve değişmeyen şeritler yeniden gönderilmez. Arayüz ve gömülü yazı tipi Türkçe karakterleri destekler.

<a id="studio"></a>

## SuddMind Studio

SuddMind Studio, Türkçe arayüzlü bir Tkinter masaüstü uygulamasıdır. Cihaz telemetrisine abone olur, her paketi doğrular ve delta, teta, alfa, beta, gama ve teta/beta grafiklerini Matplotlib ile çizer. Alfa, beta ve gama grafikleri alt bantları da gösterir.

| `oturumlar/` içindeki çıktı | İçerik |
|---|---|
| `Oturum N.json` | Üst veriler, benzersiz ölçümler, olaylar ve betimsel istatistikler |
| `kayit_gunlugu/Oturum N.jsonl` | Alınan paketlerin günlüğü |
| `Oturum N - Analiz.txt` | Oturum raporu ve çalışma planı |

Studio yalnızca kendisine ulaşan paketleri kaydeder. Geç bağlanırsa rapor, oturumun başının eksik olduğunu belirtir.

<a id="network"></a>

## Ağ Mimarisi

![Ağ şeması: telemetri ESP32'den EMQX Cloud üzerinden Studio'ya gider, geri bildirim ters yönde döner](Images/mqtt-baglantilari.png)

ESP32 ile bilgisayar farklı ağlarda olabilir, çünkü ikisi de EMQX Cloud'a 8883 portundan TLS ile bağlanır. ESP32, 2,4 GHz Wi-Fi ve ESP_SSLClient üzerinden BearSSL kullanır. Studio, Paho MQTT kullanır ve en az TLS 1.2 ister.

Bulut bağlantısı kurulamazsa Bluetooth 45 saniye sonra başlar. Ölçüm, kalibrasyon ve uyarılar cihazda sürer, ancak Studio'ya veri ulaşmaz.

<a id="signal"></a>

## EEG Sinyal İşleme

### Ölçülen bantlar

Başlık saniyede yaklaşık bir kez sekiz bant gücü bildirir. Aşağıdaki aralıklar NeuroSky protokolünden alınmıştır. Değerlerin birimi yoktur, yalnızca birbirlerine göre ve zaman içinde karşılaştırıldıklarında anlam taşırlar.

| Bant | Aralık (Hz) | Uyarıda kullanılır | Yorum notu |
|---|---:|:---:|---|
| Delta | 0,5–2,75 | Hayır | Göz kırpma ve göz hareketi artefaktlarıyla çakışır |
| Teta | 3,5–6,75 | **Evet** | Zihinsel çaba, çalışma belleği ve uykululukla değişebilir |
| Alt alfa | 7,5–9,25 | **Evet** | Üst alfadan farklı yönde değişebilir |
| Üst alfa | 10–11,75 | **Evet** | Gözlerin açık veya kapalı olmasından etkilenir |
| Alt beta | 13–16,75 | **Evet** | Görev sırasındaki etkinlikle değişebilir |
| Üst beta | 18–29,75 | Hayır | Kas etkinliği içerebilir |
| Alt gama | 31–39,75 | Hayır | Kas gürültüsüne duyarlıdır |
| Orta gama | 41–49,75 | Hayır | Yüz, alın ve çene kaslarına duyarlıdır |

Genel değişimi gösterdikleri (Global RMS) ve öneri türünün seçilmesine yardımcı oldukları için sekiz bandın tamamı kalibre edilir, puanlanır ve kaydedilir. Uyarıyı yalnızca teta, alt alfa, üst alfa ve alt beta başlatabilir. Bu, prototipe ait bir tasarım tercihidir. Etiketli dikkat verisiyle optimize edilmemiş veya doğrulanmamıştır.

### Baytlardan özniteliklere

1. **Çözümleme.** Durum makinesi iki `0xAA` eşzamanlama baytını bulur, uzunluğu (en fazla 169 bayt) denetler ve sağlama toplamını doğrular. Paket, tamamı çözülmeden verileri değiştirmez.
2. **Denetim.** Poor Signal 0 olmalı, sinyal ve bant verileri en fazla 2,5 saniyelik olmalıdır.
3. **Pencere.** Örnekler 10 saniyelik pencerelerde toplanır. En az 8 geçerli örnek gerekir ve ardışık örneklerin arası 0,5 ile 2,5 saniye olmalıdır.
4. **Hatada sıfırlama.** Zayıf temas, atlanan örnek veya sıfır değerli bir çekirdek bant, tamamlanmamış pencereyi iptal eder.
5. **Ortalama.** Her bandın penceredeki $N$ örnek üzerinden ortalaması alınır:

```math
\bar{P}_b = \frac{1}{N}\sum_{i=1}^{N} P_{b,i}
```

### Türetilen oranlar

```math
\begin{aligned}
\frac{\theta}{\beta} &= \frac{P_{\theta}}{P_{\text{alt }\beta} + P_{\text{üst }\beta}} \\[6pt]
\frac{\theta}{\alpha} &= \frac{P_{\theta}}{P_{\text{alt }\alpha} + P_{\text{üst }\alpha}} \\[6pt]
EI &= \frac{P_{\beta}}{P_{\alpha} + P_{\theta}}
\end{aligned}
```

Teta/beta oranı, teta/alfa oranı ve engagement index ($EI$) yardımcı bilgi olarak kaydedilir. Uyarıyı etkilemez.

<a id="calibration"></a>

## Kişisel Kalibrasyon

Her oturum referanssız başlar. İlk 18 geçerli pencere, yani en az 180 saniyelik veri, kişisel referansı oluşturur. Zayıf temas kalibrasyonu uzatır.

Her pencere ortalamasına logaritmik dönüşüm uygulanır:

```math
x_b = \log_{10}\left(1 + \bar{P}_b\right)
```

Welford algoritması ortalama ve varyansı anlık günceller, bu yüzden önceki pencereleri saklamak gerekmez:

```math
\begin{aligned}
\delta_n &= x_n - \mu_{n-1} \\
\mu_n &= \mu_{n-1} + \frac{\delta_n}{n} \\
M_{2,n} &= M_{2,n-1} + \delta_n\left(x_n - \mu_n\right) \\
\sigma &= \sqrt{\frac{M_{2,n}}{n-1}}
\end{aligned}
```

Kalibrasyon tamamlanınca referans sabitlenir. Mola referansı korur. Etkin oturumda Bluetooth yeniden bağlanırsa kalibrasyon baştan başlar.

<a id="anomaly"></a>

## Anomali Tespit Algoritması

![Karar akışı: ölçüm, pencere, kalibrasyon, izleme ve karar](Images/karar-akisi.png)

Algılayıcı, kişiselleştirilmiş bir istatistiksel modeldir. Eğitilmiş bir sinir ağı değildir ve o oturumun kalibrasyonu dışında eğitim verisi kullanmaz.

**1. Her bant için Z skoru.** 0,05 alt sınırı, çok küçük standart sapmaların aşırı skor üretmesini önler:

```math
Z_b = \frac{x_b - \mu_b}{\max\left(\sigma_b,\ 0.05\right)}
```

**2. Özet skorlar.** $C$ çekirdek bantların kümesidir: teta, alt alfa, üst alfa ve alt beta.

```math
\begin{aligned}
\mathrm{Global\ RMS} &= \sqrt{\frac{1}{8}\sum_{b=1}^{8} Z_b^2} \\[6pt]
\mathrm{Core\ RMS} &= \sqrt{\frac{1}{4}\sum_{b \in C} Z_b^2} \\[6pt]
\mathrm{Core\ Max} &= \max_{b \in C}\left|Z_b\right|
\end{aligned}
```

**3. Karar.** Uyarı için art arda iki geçerli pencere, $k-1$ ve $k$, gerekir:

```math
\text{Uyarı}_k \iff \min\left(\mathrm{Core\ Max}_{k-1},\ \mathrm{Core\ Max}_{k}\right) \ge 2.87
```

| Skor | Amacı |
|---|---|
| Core Max | Uyarı kararını verir |
| Core RMS | Dört çekirdek bandın ortak sapmasını gösterir |
| Global RMS | Sekiz bandın ortak sapmasını gösterir |

- Mutlak değer kullanıldığı için artış da azalış da hesaba katılır.
- İki pencerede eşiği aşan bandın aynı olması gerekmez.
- 15 saniyeyi aşan boşluk veya eksik pencere sayacı sıfırlar.
- 2,87 deneysel bir eşiktir. Klinik olarak doğrulanmamıştır. Şemada "2,87'den büyük" yazsa da kod 2,87'ye eşit değeri de kabul eder.

<a id="ai"></a>

## Yapay Zekâ Destekli Geri Bildirim

Mola önerilip **önerilmeyeceğine** ESP32 karar verir. **Hangi tür** önerinin uygun olduğunu Studio seçer, cümleyi Gemini yazar.

| Studio uyarı öncesi ölçümü bu sırayla denetler | Mola konusu |
|---|---|
| Üst beta ile en az bir gama bandında Z ≥ 2,87 | Omuzları ve elleri gevşetme |
| Alt veya üst alfada Z ≥ 2,87 | Uzağa bakma |
| Tetada Z ≥ 2,87 | Görevi küçük bir adıma bölme |
| Hiçbiri değilse veya uyarı elle verildiyse | Genel mola |

| Aşama | Davranış |
|---|---|
| Uyarı | Studio, seçilen konu için iki cümlelik Türkçe öneri ister |
| TFT | En fazla 55 karakterlik cümle cihaza gönderilir ve mola ekranında kayar |
| Ses | Edge TTS aynı kısa cümleyi bilgisayarda Türkçe okur |
| Oturum sonu | Studio özeti yerelde hesaplar, ardından Gemini'den genel bir teknik üzerine çalışma planı ister |

Gemini herkese açık API'si üzerinden kullanılır. Bu proje için eğitilmemiş veya ince ayar yapılmamıştır. Kodda ana model olarak `gemini-3.5-flash-lite`, yedek olarak `gemini-3.1-flash-lite` tanımlıdır.

<details>
<summary><strong>Hata yönetimi ve yedek davranış</strong></summary>

| Durum | Davranış |
|---|---|
| Gemini hatası veya kullanılamayan metin | Yedek modele geçerek en fazla üç deneme yapılır. 10 saniyeden sonra yeni deneme başlamaz |
| Kimlik veya kota hatası (401, 403, 429) | Denemeler durur ve hata Studio'da görünür |
| Bütün denemeler başarısız | Öneri gönderilmez. Cihaz standart mola ekranını korur |
| API anahtarı yok | Ölçüm ve kayıt sürer. Öneri ve ses kapalıdır |
| Edge TTS hatası | Yazılı öneri kullanılmaya devam eder |
| Geç gelen öneri | Mola değiştiyse veya bittiyse atılır |
| Çalışma planı alınamadı | Rapor, yerel ölçüm özetiyle kaydedilir |

</details>

Grafik, kayıt, öneri, ses ve son rapor için **Studio açık olmalıdır**. Studio kapalıyken ESP32 yine kalibrasyon yapabilir, sapmayı bulabilir ve standart mola ekranını gösterebilir. Öneriler internet bağlantısına, dış servislerin erişilebilirliğine ve kotasına bağlıdır.

Bu servislere gönderilen veriler [Güvenlik ve Gizlilik](#security) bölümünde açıklanır.

<a id="challenges"></a>

## Mühendislik Zorlukları ve Çözümler

| Sorun | Kök neden | Mühendislik çözümü | Sonuç |
|---|---|---|---|
| TLS bağlantısından sonra Bluetooth başlarken cihaz yeniden başladı | TLS bağlantısı boş belleği yaklaşık 46 KB azaltmıştı; olası neden yetersiz bellek | 4.096 bayt alım ve 1.024 bayt gönderim tamponuyla sınırlandırılmış BearSSL'e geçildi | Denenen yapılandırmada Bluetooth ve bulut birlikte çalıştı |
| Wi-Fi, TLS ve Bluetooth Classic sınırlı belleği paylaşıyor | Hepsi başlangıçta bellek istiyor | Bluetooth, MQTT'yi bekler veya 45 saniye sonra başlar; her aşamada bellek kaydedilir | Denetimli başlatma sırası |
| Bir testte 2.308 baytlık bellek ayırma hatası oluştu | Belirlenemedi; parçalanma doğrulanmadı, elenmedi de | Ayırma hatası bildirimi ile boş, en düşük ve en büyük blok kayıtları | **Açık** |
| Cihaz ve bilgisayar farklı ağlarda ya da bağlantı kesiliyor | İki tarafın da her ağdan erişilebilen bir aracıya ihtiyacı var | EMQX Cloud, otomatik yeniden bağlanma ve açıklamalı hata mesajları | Farklı ağlarda çalışır; çevrimdışıyken üretilen telemetri kaybolur |
| Bozuk veya eksik EEG paketleri | Bluetooth SPP, mesaj sınırı olmayan bir bayt akışıdır | Uzunluk ve sağlama toplamını doğrulayan durum makinesi | Geçersiz paket veriyi değiştirmez; öz testlerle denetlenir |
| Bantlar güncel görünürken Poor Signal 200'dü | Verinin güncelliği ile sensör teması birbirinden bağımsızdır | Örnek kabul edilmeden iki koşul birlikte denetlenir | Bu tür örnekler kalibrasyona girmez |
| Gemini veya ses servisi kullanılamıyor | Dış ağ, kota veya servis hatası | Süre sınırları, yedek model ve yerel özet | Yerel karar etkilenmez; öneri eksik kalabilir |
| Öneri yanlış molada görünebilir | Metin eşzamansız üretilir | Oturum kimliği ve uyarı numarası iki tarafta da eşleştirilir | Geç gelen öneriler atılır |

### TLS bellek karşılaştırması

| TLS kurulumu | MQTT/TLS bağlantısından sonra gözlenen bellek farkı |
|---|---:|
| İlk uygulama | yaklaşık 46 KB |
| BearSSL uygulaması | yaklaşık 11,6 KB |
| **Fark** | **yaklaşık %75 daha düşük** |

Bu değerler belirli bağlantı testlerinde gözlenen bellek farklarıdır. Yalnızca bağlantıyı anlatır. Cihazın toplam bellek kullanımının %75 azaldığı anlamına gelmez.

### Süren kararlılık sorunları

Bir testte ekran mola durumunda kaldı ve grafikler durdu. `n` komutu oturumu sürdürdü ve kalibrasyon 18/18 olarak korundu. 2.308 baytlık bellek ayırma hatası da aynı testte oluştu, ancak iki olayı ilişkilendirmek için yeterli kanıt yok.

<a id="results"></a>

## Deneysel Sonuçlar

Bu değerler **tek katılımcıyla** yapılan canlı bir oturumun seri monitör çıktısından alınmıştır. Arayüz önizlemelerindeki örnek verilerden ayrıdır.

![Beş seçili pencerede Core Max değerlerinin 2,87 eşiğiyle karşılaştırması. Yalnızca ilk göz kapatma denemesi eşiği aşıyor](Images/canli-deneme.png)

| Etkinlik | Core Max | Cihaz durumu |
|---|---:|---|
| Okuma, 60. saniye | 1,75 | Uyarı yok |
| Okuma, 120. saniye | 1,19 | Uyarı yok |
| Gözler kapalı, ilk deneme | 3,29 | Uyarı |
| Kısa video | 1,76 | Uyarı yok |
| Gözler kapalı, tekrar | 0,68 | Uyarı yok |

Her çubuk 10 saniyelik tek bir geçerli penceredir, etkinliğin ortalaması değildir.

- **Referanstan sapma.** Seçilen okuma ve video pencereleri 1,19 ile 1,76 arasında kaldı.
- **Alfa değişimi ve eşik aşımı.** İlk göz kapatma denemesinde üst alfa Z skoru 3,2852'ye ulaştı. Cihaz art arda iki aşım kaydedip uyarı verdi. Öneri bilgisayardan duyuldu.
- **Sonraki pencereler.** Seçilen video ve tekrar pencerelerinde Core Max eşiğin altındaydı. Bu, molanın toparlanma sağladığını kanıtlamaz.
- **Tekrarlanabilirlik.** Göz kapatma tekrarında uyarı oluşmadı. Aynı eylem her seferinde aynı tepkiyi üretmedi.

Oturum, ölçümden sesli geri bildirime kadar olan zincirin çalıştığını gösterir. Tespit doğruluğunu ölçmez. Bağımsız bir dikkat veya performans ölçümü alınmadı, istatistiksel test yapılmadı.

<a id="installation"></a>

## Kurulum ve Yapılandırma

[Yukarıdaki donanım](#hardware), Arduino IDE, Python 3, bir EMQX Cloud dağıtımı ve öneriler için Gemini API anahtarı gerekir.

```bash
git clone https://github.com/MehmetErdemMorgul/SuddMind.git
cd SuddMind
```

<details>
<summary><strong>1. EMQX Cloud</strong></summary>

1. 8883 portunda TLS kullanan bir dağıtım oluştur ve adresini not al.
2. ESP32 ve Studio için iki ayrı kullanıcı oluştur.
3. CA sertifikasını indir.
4. Her kullanıcıyı yalnızca gereken topic'lerle sınırla:

| Kullanıcı | Yayımlama | Abone olma |
|---|---|---|
| ESP32 | `suddmind/YOUR_DEVICE_ID/telemetry` | `suddmind/YOUR_DEVICE_ID/feedback` |
| Studio | `suddmind/YOUR_DEVICE_ID/feedback` | `suddmind/YOUR_DEVICE_ID/telemetry` |

Cihaz kimliği ilk açılışta üretilir. Topic izinlerini cihaz yazılımını yükledikten sonra tamamla.

</details>

<details>
<summary><strong>2. ESP32 yazılımı</strong></summary>

1. Arduino IDE'ye ESP32 kart paketini kur ve **ESP32 Dev Module** kartını seç.
2. **Adafruit GFX Library**, **Adafruit ST7735 and ST7789 Library**, **PubSubClient** ve **ESP_SSLClient** kütüphanelerini kur.
3. `Script/SuddMind/SuddMind.ino` dosyasını aç.
4. `Secrets.h` dosyasını doldur. Kaynak dosyadaki yer tutucular Türkçedir:

```cpp
#define WIFI_SSID      "YOUR_WIFI_SSID"        // 2,4 GHz ag
#define WIFI_PASSWORD  "YOUR_WIFI_PASSWORD"
#define EEG_BT_ADDRESS "YOUR_HEADSET_ADDRESS"  // AA:BB:CC:DD:EE:FF
#define MQTT_HOST      "YOUR_MQTT_HOST"        // mqtts:// ve port olmadan
#define MQTT_USERNAME  "YOUR_MQTT_USERNAME"    // ESP32 kullanicisi
#define MQTT_PASSWORD  "YOUR_MQTT_PASSWORD"
```

5. `Certificate.h` içindeki yer tutucu bloğu, `BEGIN` ve `END` satırlarıyla birlikte CA sertifikasının tamamıyla değiştir.
6. Yazılımı yükle, seri monitörü **115200 baud** hızında aç ve kartı yeniden başlat.
7. Şu satırdaki 16 karakterlik cihaz kimliğini kopyala:

```text
Telemetry Topic: suddmind/YOUR_DEVICE_ID/telemetry
```

Program sığmazsa **Tools > Partition Scheme** menüsünden daha geniş uygulama alanı olan bir düzen seç.

</details>

<details>
<summary><strong>3. SuddMind Studio</strong></summary>

```bash
pip install "paho-mqtt>=2" matplotlib google-genai edge-tts pygame-ce
```

`Script/SuddMindStudio/main.py` dosyasının başındaki ayarları doldur:

| Ayar | Değer |
|---|---|
| `BROKER` | `YOUR_MQTT_HOST` |
| `ROOT_CA` | ESP32'de kullanılan CA sertifikasının aynısı |
| `USERNAME` | Studio için oluşturulan MQTT kullanıcısı |
| `TOPIC` | `suddmind/YOUR_DEVICE_ID/telemetry` |

Studio, MQTT şifresini ve Gemini API anahtarını açılışta sorar. Sormaması için bunları açık olan PowerShell penceresinde tanımla:

```powershell
$env:SUDDMIND_MQTT_PASSWORD = "YOUR_MQTT_PASSWORD"
$env:GEMINI_API_KEY = "YOUR_GEMINI_API_KEY"
```

</details>

<a id="usage"></a>

## Kullanım ve Seri Komutlar

1. Başlığı tak. Alın sensörü ve kulak klipsi tene değmelidir.
2. ESP32'yi çalıştır ve bağlantı simgelerini bekle.
3. Studio'yu başlat:

   ```bash
   cd Script/SuddMindStudio
   python main.py
   ```

4. Oturumu başlatmak için seri monitörden `s` gönder.
5. Kalibrasyon 18/18 olana kadar normal şekilde çalış.
6. Moladan sonra devam etmek için `n` gönder.
7. Bitirmek için `e` gönder ve rapor hazır olana kadar Studio'yu açık tut.

Komutlar tek ve **küçük** harflerdir.

| Komut | Oturum denetimi | Komut | Durum ve testler |
|:---:|---|:---:|---|
| `s` | Oturumu başlat | `v` | Genel sistem durumu |
| `a` | Elle mola başlat | `h` | Bellek durumu |
| `n` | Moladan sonra devam et | `b` | Bluetooth durumu |
| `e` | Oturumu bitir | `g` | EEG çözümleyici durumu |
| `r` | Karşılama ekranına dön | `p` | Son öznitelik penceresi |
| | | `l` | Kalibrasyon ve skor durumu |
| | | `t` | EEG çözümleyici öz testi |
| | | `f` | Öznitelik çıkarıcı öz testi |
| | | `m` | Anomali modeli öz testi |
| | | `i` | Öznitelik ve model entegrasyon testi |

`r` rapor oluşturmaz. Önce `e` kullan.

<details>
<summary><strong>Sorun giderme</strong></summary>

| Belirti | Kontrol et |
|---|---|
| `Gecersiz EEG adresi` | Başlık adresinin biçimi |
| `Sertifika yüklenemedi` | `ROOT_CA` hâlâ yer tutucuyu içeriyor olabilir |
| ESP32'de TCP veya TLS hatası | Sunucu adresi, sertifika ve internet erişimi |
| MQTT bağlı ama veri yok | `TOPIC` içindeki cihaz kimliği ve sunucu izinleri |
| `Zayıf temas` veya `Sinyal yok` | Alın sensörü, kulak klipsi ve başlığın pili |
| Kalibrasyon ilerlemiyor | Poor Signal kesintisiz 0 olmalı |
| Cihaz mola ekranında kalıyor | `n` gönder |
| Bluetooth başlarken yeniden başlatma | `h` ile bellek durumu |

</details>

<a id="mqtt"></a>

## MQTT İletişimi

| Topic | Yön | İçerik |
|---|---|---|
| `suddmind/{cihaz_id}/telemetry` | ESP32'den Studio'ya | Bantlar, sinyal kalitesi, kalibrasyon, skorlar ve oturum durumu |
| `suddmind/{cihaz_id}/feedback` | Studio'dan ESP32'ye | Oturum kimliği, uyarı sayısı ve öneri |

İki topic de QoS 0 ile ve mesaj saklamadan çalışır. Geçersiz ölçümler tahmini değerle değil, `null` olarak gönderilir.

<details>
<summary><strong>Mesaj örnekleri</strong></summary>

Örnek değerlerle kısaltılmış telemetri:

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

Geri bildirim:

```json
{"session_id":"0123456789abcdef","warning_count":1,"tft":"20 saniye uzağa bak."}
```

Cihaz yazılımı geri bildirimi yalnızca molada ve oturum kimliği ile uyarı sayısı eşleşirse kabul eder.

</details>

<a id="structure"></a>

## Depo Yapısı

```text
SuddMind/
├── Articles/              Araştırma makaleleri ve NeuroSky protokolü
├── Images/                Kapak ve teknik şemalar
│   ├── Device/            TFT önizlemeleri ve animasyon
│   └── Studio/            Studio arayüz önizlemeleri
├── Script/
│   ├── SuddMind/          ESP32 yazılımı
│   └── SuddMindStudio/    Python masaüstü uygulaması
├── README.md
└── README.tr.md
```

<details>
<summary><strong>Kaynak dosyalar</strong></summary>

| Cihaz yazılımı | Sorumluluğu |
|---|---|
| `SuddMind.ino` | Ana döngü, seri komutlar ve eşgüdüm |
| `BluetoothManager` | FreeRTOS görevinde başlık bağlantısı ve bayt kuyruğu |
| `EEGManager` | ThinkGear paketlerinin çözümlenmesi |
| `FeatureExtractor` | 10 saniyelik pencereler ve öznitelikler |
| `MLManager` | Kalibrasyon, skorlar ve karar |
| `SessionManager` | Hazır, aktif, mola ve bitti durumları |
| `WiFiManager`, `MQTTManager` | Ağ, telemetri ve geri bildirim |
| `DisplayManager` | Gömülü yazı tipleri, ekranlar ve kayan metin |
| `EEGData.h`, `EEGTelemetry.h` | Ortak veri yapıları |
| `Config.h` | Pinler ve aralıklar |
| `Secrets.h`, `Certificate.h` | Kimlik bilgileri ve CA sertifikası; doldurulmalıdır |

| Studio | Sorumluluğu |
|---|---|
| `main.py` | Arayüz, MQTT, grafikler, kayıtlar ve raporlar |
| `AIManager.py` | Mola konusu seçimi ve Gemini istekleri |
| `VoiceManager.py` | Edge TTS ile Türkçe seslendirme |
| `mqtt_config.json` | Eski topic ayarı; mevcut kod okumaz |

</details>

<a id="testing"></a>

## Test ve Doğrulama

| Test | Nasıl çalıştırılır? | Kapsam |
|---|---|---|
| Paket çözümleyici | Cihazda `t` | Geçerli paket, negatif ham değer, hatalı sağlama toplamı, bozuk veri |
| Öznitelik çıkarıcı | Cihazda `f` | Ortalama ve oranlar, yinelenen veri, zayıf sinyal, veri boşluğu |
| Anomali modeli | Cihazda `m` | Varyans, eşik, eskimiş veri ve normale dönüş dahil 15 denetim |
| Entegrasyon | Cihazda `i` | Sekiz bandın modele doğru aktarılması |
| Mola konusu seçimi | `python AIManager.py --offline` | İnternet ve API anahtarı olmadan beş durum |
| Ses | `python VoiceManager.py` | Ses çıkışı; internet gerekir |

Bu testler sentetik girdilerle yazılımın davranışını denetler. Algılayıcıyı insan dikkatiyle karşılaştırarak doğrulamaz. Depoda henüz otomatik derleme veya sürekli entegrasyon yoktur.

<a id="security"></a>

## Güvenlik ve Gizlilik

| Alan | Mevcut uygulama |
|---|---|
| İletim | 8883 portunda TLS üzerinden MQTT |
| Sunucu doğrulama | ESP32, sunucuyu ağ saatini kullanarak tanımlı CA ile denetler. Studio sunucu adını da denetler |
| Kimlik doğrulama | Cihaz ve Studio için ayrı MQTT kullanıcı adı ve şifresi kullanılabilir |
| Studio kimlik bilgileri | MQTT şifresi ve API anahtarı açılışta girilir veya ortam değişkeninden okunur, kodda saklanmaz |
| Cihaz kimlik bilgileri | `Secrets.h` içinde ve cihaz yazılımında düz metin olarak bulunur |
| Oturum kayıtları | Bilgisayarda şifrelenmemiş JSON ve metin dosyaları olarak saklanır |

| Servis | Aldığı veri |
|---|---|
| EMQX Cloud | Bant güçleri, skorlar ve oturum durumu |
| Gemini | Yorum kuralları, genel bir mola veya çalışma konusu ve son öneriler; EEG değeri gönderilmez |
| Edge TTS | Seslendirilecek cümle |

Gemini'ye gönderilen mola konusu EEG skorlarına göre seçildiği için ölçüm hakkında sınırlı ve dolaylı bilgi taşır. Ham EEG örnekleri hiçbir bulut servisine gönderilmez.

**Kalan sınırlılıklar.** Proje flash şifrelemesini yapılandırmaz, seri komutlarda kimlik doğrulama yoktur ve seri günlük Wi-Fi adını, IP adresini ve cihaz kimliğini gösterir. EEG kayıtları kişisel veridir. `oturumlar/` klasörünü, doldurulmuş `Secrets.h` veya `main.py` dosyasını hiçbir zaman yayımlama. Proje herhangi bir yasal uyumluluk iddiasında bulunmaz.

<a id="science"></a>

## Bilimsel Arka Plan

Bu makaleler projenin EEG'yi nasıl yorumladığına kaynaklık eder. SuddMind'ı doğrulamazlar: çok kanallı donanım, denetimli görevler ve farklı yöntemler kullandıkları için doğruluk oranları burada geçerli değildir.

| Çalışma | İlgili gözlem | Projeyle ilişkisi |
|---|---|---|
| Tanaka ve ark. (2012) | Zorlayıcı 2-back görevi orta hat tetasını artırdı, arka bölgelerde alfa ve betayı düşürdü. Kolay görevde katılımcılar yorgunluk bildirse de EEG değişmedi | EEG değişimi göreve bağlıdır; uyarı olmaması yorgunluk olmadığını göstermez |
| Trejo ve ark. (2015) | Uzun aritmetik görevinde ön bölge tetası %29, parietal alfa %44 arttı. Kişisel modeller uyanık ve yorgun dönemleri ayırdı | Kişiyi kendi referansıyla karşılaştırmayı destekler |
| Li ve ark. (2020) | Dinlenmede göreceli alt alfa artarken üst alfa azaldı | İki alfa alt bandının ayrı izlenmesini destekler |
| Yang ve ark. (2026) | Yorgunluk sınıflandırması gözler kapalıyken %90,37, açıkken %86,54 doğruluğa ulaştı | Gözlerin durumu ölçüm koşulunun parçasıdır |
| Aricò ve ark. (2016) | Hava trafik kontrolü simülasyonunda kişisel EEG iş yükü eşiğiyle açılan destek iş yükünü azalttı | Kalibrasyon, eşik ve destekten oluşan benzer bir yapı |
| Enriquez-Geppert ve ark. (2017) | Geri bildirim tasarımı, artefaktlar, kişiselleştirme ve kontrol gruplarını inceledi | Gelecek çalışmaların tasarımına yol gösterir; SuddMind bir neurofeedback eğitimi değildir |

**Literatürün desteklediği gözlemler:** kişisel farklılıklar önemlidir, zorlayıcı çalışmada teta ve alfa değişebilir, alfa değişiminin yönü koşullara bağlıdır.

**Projeye özgü tercihler:** 10 saniyelik pencere, 18 kalibrasyon penceresi, 0,05 alt sınırı, dört çekirdek bant, 2,87 eşiği ve iki pencere kuralı.

<details>
<summary><strong>Kaynakça</strong></summary>

1. Tanaka, M., Shigihara, Y., Ishii, A., Funakura, M., Kanai, E., & Watanabe, Y. (2012). Effect of mental fatigue on the central nervous system: an electroencephalography study. *Behavioral and Brain Functions, 8*, 48. [doi:10.1186/1744-9081-8-48](https://doi.org/10.1186/1744-9081-8-48)
2. Trejo, L. J., Kubitz, K., Rosipal, R., Kochavi, R. L., & Montgomery, L. D. (2015). EEG-based estimation and classification of mental fatigue. *Psychology, 6*, 572–589. [doi:10.4236/psych.2015.65055](https://doi.org/10.4236/psych.2015.65055)
3. Li, G., Huang, S., Xu, W., Jiao, W., Jiang, Y., Gao, Z., & Zhang, J. (2020). The impact of mental fatigue on brain activity: a comparative study both in resting state and task state using EEG. *BMC Neuroscience, 21*, 20. [doi:10.1186/s12868-020-00569-1](https://doi.org/10.1186/s12868-020-00569-1)
4. Yang, X., Zhou, J., Chen, Z., Jing, Y., Xie, Y., Yu, H., Yao, Y., Jiang, C., & Li, C. (2026). Assessing cumulative mental fatigue via EEG-based machine learning in a multiday high-intensity contest. *Journal of Integrative Neuroscience, 25*(6), 49347. [doi:10.31083/JIN49347](https://doi.org/10.31083/JIN49347)
5. Aricò, P., Borghini, G., Di Flumeri, G., Colosimo, A., Bonelli, S., Golfetti, A., Pozzi, S., Imbert, J.-P., Granger, G., Benhacene, R., & Babiloni, F. (2016). Adaptive automation triggered by EEG-based mental workload index: a passive brain-computer interface application in realistic air traffic control environment. *Frontiers in Human Neuroscience, 10*, 539. [doi:10.3389/fnhum.2016.00539](https://doi.org/10.3389/fnhum.2016.00539)
6. Enriquez-Geppert, S., Huster, R. J., & Herrmann, C. S. (2017). EEG-neurofeedback as a tool to modulate cognition and behavior: a review tutorial. *Frontiers in Human Neuroscience, 11*, 51. [doi:10.3389/fnhum.2017.00051](https://doi.org/10.3389/fnhum.2017.00051)
7. NeuroSky, Inc. (2015). *MindSet Communications Protocol*.

</details>

<a id="limitations"></a>

## Sınırlılıklar

- **Tek kanal.** Başlık yalnızca alından ölçer. Literatürdeki parietal ve oksipital bulgular doğrudan sınanamaz.
- **Artefaktlar.** Göz kırpma, kas etkinliği ve hareket bantları etkileyebilir. Poor Signal değerinin 0 olması bütün artefaktların temizlendiğini göstermez.
- **Doğrulanmamış eşik.** 2,87 değeri etiketli dikkat veya performans verisiyle sınanmamıştır.
- **Tek katılımcı.** Kaydedilen gözlemler genellenemez.
- **Sabit referans.** Uzun oturumda sensör temasında veya fizyolojide yavaş değişimler sapma gibi görünebilir.
- **Masaüstü bağımlılığı.** Kayıt, öneri, ses ve rapor için Studio gerekir.
- **Elle denetim.** Oturumlar seri monitörden yönetilir.

<a id="future"></a>

## Gelecek Geliştirmeler

Bu bölümdeki hiçbir özellik henüz uygulanmamıştır.

| Alan | Planlanan çalışma |
|---|---|
| Verimli süre | Verimli saatin tahmin edilip edilemeyeceğini sınamak için EEG'yi görev çıktısı ve kişinin kendi puanıyla eşleştirmek |
| Doğrulama | Farklı görevler ve bağımsız performans ölçümleriyle çok katılımcılı çalışmalar |
| Tespit | Uyarlanabilir eşik optimizasyonu, daha iyi artefakt ayıklama ve ileri modellerin değerlendirilmesi |
| Yazılım | Bağımsız bulut tabanlı yapay zekâ servisi ve mobil uygulama desteği |
| Donanım | Bağımsız ses donanımı, fiziksel düğmeler, özel PCB ve kutu |
| Güvenilirlik | Ek bellek optimizasyonu ve uzun süreli testler |

<details>
<summary><strong>Uzun vadeli araştırma fikri: DEHB değerlendirmesine destek</strong></summary>

Günlük masa başı çalışmalarda alınan uzun kayıtlar, ileride dikkat eksikliği ve hiperaktivite bozukluğunu (DEHB) değerlendiren uzmanlar için ek bilgi olarak araştırılabilir. Bunun için klinik iş birliği, etik kurul onayı ve özel bir çalışma gerekir.

- FDA 2013'te EEG teta/beta oranına dayanan NEBA'ya yalnızca klinisyenin değerlendirmesini desteklemesi için izin verdi. Sistem [tek başına tanı testi değildir](https://www.accessdata.fda.gov/cdrh_docs/pdf11/k112711.pdf).
- Amerikan Nöroloji Akademisi, bu oranın araştırma dışında [DEHB tanısını doğrulamak için kullanılmamasını](https://pmc.ncbi.nlm.nih.gov/articles/PMC5135022) önerir.
- NEBA başın tepesindeki Cz noktasından ölçer. SuddMind alından ölçtüğü için o sonuçlar buraya aktarılamaz.

SuddMind DEHB tanısı koyamaz ve DEHB olmadığını da gösteremez. DEHB'den şüphelenen kişiler bir sağlık uzmanına başvurmalıdır.

</details>

<a id="documentation"></a>

## Dokümantasyon

| Belge | İçerik |
|---|---|
| [README.md](README.md) | Bu belgenin İngilizce sürümü |
| [Articles/](Articles) | Yukarıdaki makaleler, Li ve ark. çalışmasının Türkçe çevirisi ve NeuroSky protokolü |
| [Images/](Images) | Teknik şemalar ve arayüz önizlemeleri |
| [Script/SuddMind/](Script/SuddMind) | Cihaz yazılımının kaynak kodu |
| [Script/SuddMindStudio/](Script/SuddMindStudio) | Masaüstü uygulamasının kaynak kodu |

<!-- TODO: Depoya geri eklenirse proje raporu ve teknik şema PDF'lerine bağlantı ver. -->

<a id="author"></a>

## Geliştirici

**Mehmet Erdem Morgül**<br>
Bilişim Sistemleri Mühendisliği, Kocaeli Üniversitesi<br>
[github.com/MehmetErdemMorgul](https://github.com/MehmetErdemMorgul)

<p align="right"><a href="#top">Başa dön</a></p>
