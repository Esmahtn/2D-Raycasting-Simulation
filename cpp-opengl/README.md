# 2D Işın İzleme (Raycasting) ve Dinamik Gölge Simülasyonu — C++ / OpenGL

Bu klasör, ana dizindeki Python (OpenCV/NumPy) projesinin **C++ ve OpenGL** ile yeniden yazılmış sürümüdür. Aynı algoritmalar (ışın–segment kesişimi, görünürlük poligonu, radyal ışık sönümü) korunmuş; render tarafı OpenCV yerine **GPU hızlandırmalı OpenGL** ile gerçekleştirilmiştir.

> Uludağ Üniversitesi Bilgisayar Mühendisliği — Bilgisayar Grafikleri dersi.

---

## 🧱 Mimari

| Katman | Python sürümü | C++ sürümü |
|---|---|---|
| Pencere & Girdi | OpenCV `imshow` / mouse callback | **GLFW** |
| Çizim | OpenCV (CPU, NumPy dizileri) | **OpenGL** (legacy/immediate mode, GPU) |
| Radyal ışık maskesi | Piksel-bazlı NumPy gradyanı | Üçgen yelpazesi (triangle fan) + Gouraud gradyanı |
| HUD metni | `cv2.putText` | `stb_easy_font` (tek başlık) |
| Vignette | NumPy çarpımı | `GL_ZERO, GL_SRC_COLOR` çarpma harmanlı grid mesh |

Görünürlük poligonu CPU'da hesaplanır (orijinaldeki algoritmanın birebir portu), ardından ışık kaynağı merkezli bir üçgen yelpazesi olarak çizilir. Yelpazenin merkezi tam parlak, kenar köşeleri ise ışığa olan uzaklığa göre `I = (1 - d/R)^{1.3}` formülüyle sönümlenir — bu sayede radyal ışık dağılımı GPU interpolasyonuyla bedavaya gelir.

---

## 📦 Bağımlılıklar

- **C++17** derleyici (MSVC, GCC veya Clang)
- **CMake 3.14+**
- **OpenGL** (sistemde mevcut)
- **GLFW** — CMake `FetchContent` ile otomatik indirilir, manuel kurulum gerekmez
- **stb_easy_font.h** — `third_party/` içinde bundle edilmiştir

İnternet bağlantısı yalnızca ilk derlemede GLFW'yi çekmek için gereklidir.

---

## 🔨 Derleme ve Çalıştırma

### Windows (Visual Studio 2022)

```powershell
cmake -S . -B build
cmake --build build --config Release
.\build\Release\raycasting.exe   # veya Ninja kullanıyorsanız: .\build\raycasting.exe
```

### Linux / macOS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/raycasting
```

> Linux'ta GLFW'nin sistem bağımlılıkları gerekebilir:
> `sudo apt install xorg-dev libgl1-mesa-dev`

---

## 🎮 Kontrol Tuşları

| Tuş | Açıklama |
|---|---|
| **Fare** | Işık kaynağını hareket ettirir |
| **`S`** | Gölge Modu (Sert → Bulanık → Fiziksel Yumuşak) |
| **`V`** | Köşelere atılan ışın çizgilerini aç/kapat |
| **`R`** | Rastgele, çakışmayan engeller üret |
| **`C`** | Renk temasını değiştir (5 tema) |
| **`P`** | Işığa duyarlı toz partiküllerini aç/kapat |
| **`F`** | Yumuşak (LERP) fare takibini aç/kapat |
| **`H`** | HUD panelini gizle/göster |
| **`Q` / `ESC`** | Çıkış |

---

## 🧮 Algoritmalar

Matematiksel detaylar (ışın–segment kesişimi, görünürlük poligonu, radyal sönüm, epsilon komşuluk optimizasyonu) ana dizindeki [README](../README.md) ile aynıdır. C++ portunda da her köşe açısına `θ ± 0.0001` rad komşu ışınlar eklenerek köşe sızıntıları önlenir.

---

## 👥 Geliştiriciler
- **Esma Hatun Akbulut** — 032190085
- **Mehmet Aykut YAR** — 032290030
