# 2D Işın İzleme (Raycasting) ve Dinamik Gölge Simülasyonu

Bu proje, **Uludağ Üniversitesi Bilgisayar Mühendisliği Bilgisayar Grafikleri** dersi kapsamında OpenCV ve NumPy kütüphaneleri kullanılarak geliştirilmiş, 2 boyutlu ortamda gerçek zamanlı ışın izleme ve fiziksel/grafiksel dinamik gölge simülasyonu uygulamasıdır.

Kullanıcı, fare hareketleriyle bir ışık kaynağını gerçek zamanlı olarak kontrol eder. Sistem, ışık kaynağından çıkan ışınların sahnedeki çokgen engellerle kesişimini hesaplayarak aydınlık ve karanlık bölgeleri (gölgeleri) dinamik olarak oluşturur.

---

## 🚀 Öne Çıkan Özellikler

- **Gelişmiş Gölge Modları (3 Farklı Seçenek):**
  1. **Sert Gölge (Hard Shadows):** Klasik keskin kenarlı gölgeler.
  2. **Bulanık Gölge (Bulanık Kenar):** Görünürlük maskesine Gaussian Blur uygulayarak elde edilen yumuşatılmış gölgeler.
  3. **Fiziksel Alan Işığı (True Soft Shadows):** Işık kaynağını tek bir nokta yerine dairesel bir alan gibi modelleyip çoklu örnekleme (multi-sampling - 5 ışın çıkış odağı) yaparak **yarı gölge (penumbra)** ve **tam gölge (umbra)** oluşturan fiziksel simülasyon.
- **Dinamik Engel Üretimi:** 'R' tuşuna basıldığında sahneye rastgele, çakışmayan ve dışbükey (convex) çokgen engeller yerleştirir.
- **İnteraktif Arayüz (HUD Panel):** Canlı FPS sayacı, hesaplama süreleri (milisaniye cinsinden), ışık kaynağı koordinatları ve etkin modları gösteren yarı saydam panel.
- **Farklı Renk Temaları:** Kehribar Sarısı (Sıcak), Siberpunk (Neon), Zümrüt Yeşili (Matrix), Buz Mavisi (Kutup) ve Stüdyo Beyazı olmak üzere 5 farklı tema seçeneği.
- **Açısal Komşuluk (Epsilon) Optimizasyonu:** Işınların engellerin tam köşesinden sızmasını veya kenarlarda kırılmasını önlemek için her köşe açısına $\theta \pm 0.0001$ radyan komşu ışınlar eklenerek kusursuz görünürlük sınırları yakalanır.

---

## 🛠️ Kullanılan Matematiksel Algoritmalar

### 1. Işın - Doğru Parçası Kesişim Denklemi
Her ışın için sahnedeki tüm engellerin kenar parçalarıyla kesişim kontrolü parametrik denklem sistemiyle çözülür.

- **Işın Tanımı:** $P = A + t \cdot \mathbf{v}$  
  Burada $A$ ışık kaynağının konumu $(l_x, l_y)$, $\mathbf{v}$ ise ışının yön vektörüdür $(\cos\theta, \sin\theta)$.
- **Kenar Segmenti Tanımı:** $Q = C + u \cdot (D - C)$  
  Burada $C$ ve $D$ segmentin başlangıç ve bitiş koordinatlarıdır.

Kesişim noktası için parametrik çözümler:
$$t = \frac{(C - A) \times (D - C)}{(B - A) \times (D - C)}$$
$$u = \frac{(C - A) \times (B - A)}{(B - A) \times (D - C)}$$

*Buradaki $\times$ işlemi, 2B dış çarpımı (cross product) temsil etmektedir: $\mathbf{a} \times \mathbf{b} = a_x b_y - a_y b_x$.*

**Geçerlilik Koşulları:**
- $0 \le u \le 1$ ise kesişim noktası kenar segmenti üzerindedir.
- $t \ge 0$ ise kesişim ışının ileri yönündedir.

Tüm aday kesişim noktaları arasından en küçük $t$ değerine sahip olan (ışık kaynağına en yakın olan) nokta nihai çarpma noktası olarak seçilir.

### 2. Görünürlük Poligonu (Visibility Polygon)
Toplanan tüm köşelerin açıları $\theta = \text{atan2}(y_v - l_y, x_v - l_x)$ şeklinde hesaplanır. Bu açılar küçükten büyüğe sıralanır. Sıralı açılar yönünde yollanan ışınların çarptığı en yakın noktalar sırasıyla birleştirildiğinde kapalı bir görünürlük poligonu elde edilir.

### 3. Radial Işık Yoğunluğu
Işığın kaynağından uzaklaştıkça sönümlenmesini sağlamak için radial gradyan uygulanır. Yoğunluk formülü:
$$I = \max\left(0, 1 - \frac{d}{d_{max}}\right)^{1.3}$$
Burada $d$ pikselin ışığa olan uzaklığı, $d_{max}$ ise ışığın maksimum yarıçapıdır (550px).

---

## 📦 Kurulum ve Çalıştırma

### Gereksinimler
- Python 3.10+
- NumPy
- OpenCV Python

Gerekli paketleri yüklemek için terminalde aşağıdaki komutu çalıştırabilirsiniz:
```bash
pip install opencv-python numpy
```

### Çalıştırma
Projeyi çalıştırmak için terminalden `main.py` dosyasını tetikleyin:
```bash
python main.py
```

---

## 🎮 Kontrol Tuşları

Uygulama penceresi aktifken aşağıdaki tuşları kullanarak simülasyonu canlı olarak kontrol edebilirsiniz:

| Tuş | Açıklama |
|---|---|
| **`S`** | Gölge Modunu Değiştir (Sert Gölge $\rightarrow$ Bulanık Gölge $\rightarrow$ Fiziksel Yumuşak Gölge) |
| **`V`** | Köşelere atılan ışın çizgilerini görselleştirir (Aç/Kapat) |
| **`R`** | Sahnedeki engelleri rastgele ve birbirleriyle çakışmayacak şekilde yeniden üretir |
| **`C`** | Renk Temasını değiştirir (5 farklı görsel şema) |
| **`P`** | Havada süzülen ışığa duyarlı toz partiküllerini (Toz Bulutu) açar veya kapatır |
| **`F`** | Işık kaynağının fareyi yumuşak (smooth LERP) takip etmesini açar veya kapatır |
| **`H`** | HUD bilgi ve istatistik panelini gizler veya gösterir |
| **`Q` / `ESC`** | Simülasyondan güvenli şekilde çıkış yapar |

---

## 👥 Geliştiriciler
- **Esma Hatun Akbulut** - 032190085
- **Mehmet Aykut YAR** - 032290030
