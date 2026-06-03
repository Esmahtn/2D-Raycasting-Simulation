import cv2
import numpy as np
import math
import time
import random

# ==========================================
# AYARLAR VE GLOBAL DEĞİŞKENLER
# ==========================================
WIDTH, HEIGHT = 800, 600
TITLE = "2B Isin Izleme ve Dinamik Golge Simulasyonu"

# Global Işık Kaynağı Konumu
light_x, light_y = WIDTH // 2, HEIGHT // 2
target_x, target_y = WIDTH // 2, HEIGHT // 2  # Yumuşak geçiş için hedef koordinat

# Simulasyon Kontrol Değişkenleri
# Modlar: 0 = Sert Gölge, 1 = Bulanık Gölge, 2 = Fiziksel Alan Işığı (Yumuşak)
shadow_mode = 2
show_rays = False
show_hud = True
color_theme_idx = 0
enable_particles = True
enable_smoothing = True

# Renk Temaları (BGR formatında)
COLOR_THEMES = [
    {
        "name": "Kehribar Altini (Warm)",
        "light": (150, 220, 255),       # Sıcak Sarı/Altın
        "ambient": (15, 10, 20),         # Çok koyu lacivert/siyah
        "obstacle": (60, 50, 40),        # Koyu kahve/gri
        "border": (0, 180, 255)          # Parlak turuncu
    },
    {
        "name": "Siberpunk (Neon)",
        "light": (255, 100, 200),       # Magenta
        "ambient": (20, 10, 15),         # Koyu morumsu siyah
        "obstacle": (50, 30, 60),        # Koyu mor
        "border": (255, 255, 0)          # Parlak Cyan
    },
    {
        "name": "Zümrüt Yesili (Matrix)",
        "light": (150, 255, 150),       # Parlak Yeşil
        "ambient": (10, 20, 10),         # Koyu yeşil-siyah
        "obstacle": (30, 50, 30),        # Askeri yeşil
        "border": (0, 255, 0)            # Saf Yeşil
    },
    {
        "name": "Buz Mavisi (Arctic)",
        "light": (255, 230, 170),       # Açık Mavi/Beyaz
        "ambient": (20, 15, 10),         # Koyu lacivert
        "obstacle": (40, 45, 50),        # Koyu mavi-gri
        "border": (255, 200, 100)        # Gökyüzü Mavisi
    },
    {
        "name": "Klasik Beyaz (Studio)",
        "light": (255, 255, 255),       # Saf Beyaz
        "ambient": (15, 15, 15),         # Saf Siyah/Koyu Gri
        "obstacle": (40, 40, 40),        # Orta Gri
        "border": (200, 200, 200)        # Açık Gri
    }
]

# Sahnedeki Engellerin Listesi
obstacles = []
scene_edges = []
scene_vertices = []

# Havada süzülen partiküller (toz tanecikleri)
# Her eleman: [x, y, vx, vy, size, alpha_speed, current_alpha]
particles = []
NUM_PARTICLES = 120

# ==========================================
# SÜSLEME VE GÖRSEL EFEKTLER
# ==========================================

def init_particles():
    """
    Havada süzülen rastgele partikülleri başlatır.
    """
    global particles
    particles = []
    for _ in range(NUM_PARTICLES):
        particles.append([
            random.uniform(0, WIDTH),          # x
            random.uniform(0, HEIGHT),         # y
            random.uniform(-0.3, 0.3),         # vx (yavaş yatay salınım)
            random.uniform(-0.1, -0.6),        # vy (yukarı doğru yavaş yükselme)
            random.uniform(1.0, 3.0),          # boyut (yarıçap)
            random.uniform(1.0, 3.0),          # parlama hızı
            random.uniform(0.1, 1.0)           # başlangıç şeffaflığı
        ])

def update_and_draw_particles(canvas, light_intensity_mask, theme):
    """
    Partikülleri günceller ve ışık maskesindeki değerlerine göre aydınlatıp çizer.
    """
    if not enable_particles or light_intensity_mask is None:
        return
        
    t = time.time()
    
    for p in particles:
        # Pozisyonu güncelle (Rüzgar salınımı ve yukarı çıkış)
        p[0] = (p[0] + p[2] + 0.1 * math.sin(t + p[1]*0.05)) % WIDTH
        p[1] = (p[1] + p[3]) % HEIGHT
        
        px, py = int(p[0]), int(p[1])
        
        # Bu koordinatın ışık maskesindeki parlaklığını al
        brightness = light_intensity_mask[py, px]
        
        if brightness > 10:
            # Işık altındaki partikül: Parlak çiz
            factor = brightness / 255.0
            
            # Partikülün kendi salınım şeffaflığı
            pulse = 0.6 + 0.4 * math.sin(t * p[4] + p[0])
            alpha = factor * pulse
            
            # Işık rengi ile partikül parlamasını harmanla
            p_color = (
                int(theme["light"][0] * 0.7 + 255 * 0.3),
                int(theme["light"][1] * 0.7 + 255 * 0.3),
                int(theme["light"][2] * 0.7 + 255 * 0.3)
            )
            
            # Yumuşak çizim için overlay
            size = int(p[4])
            if size > 1:
                cv2.circle(canvas, (px, py), size, p_color, -1, cv2.LINE_AA)
            else:
                canvas[py, px] = p_color

def draw_vignette(canvas):
    """
    Ekrana sinematik bir karanlık köşe (vignette) efekti uygular.
    """
    # 800x600 için statik vignette maskesi (sadece ilk seferde oluşturulabilir)
    # Hızlı hesaplama için kenarlardan merkeze gradyan matris
    y, x = np.ogrid[:HEIGHT, :WIDTH]
    cx, cy = WIDTH // 2, HEIGHT // 2
    
    # Köşelere olan uzaklık kareleri
    dist_sq = (x - cx)**2 + (y - cy)**2
    max_dist_sq = cx**2 + cy**2
    
    # Kenarlara doğru karartma faktörü (merkezde 1.0, köşelerde 0.45)
    vignette = 1.0 - 0.55 * (dist_sq / max_dist_sq)
    vignette = np.clip(vignette, 0, 1)
    
    # Kanallara uygula
    canvas[:] = (canvas * vignette[:, :, np.newaxis]).astype(np.uint8)

# ==========================================
# SAHNE VE ENGEL YÖNETİMİ
# ==========================================

def generate_random_polygon(center_x, center_y, num_vertices, min_radius, max_radius):
    """
    Belirli bir merkez etrafında rastgele dışbükey (convex) bir çokgen oluşturur.
    """
    angles = [random.uniform(0, 2 * math.pi) for _ in range(num_vertices)]
    angles.sort()
    
    vertices = []
    for angle in angles:
        r = random.uniform(min_radius, max_radius)
        x = int(center_x + r * math.cos(angle))
        y = int(center_y + r * math.sin(angle))
        x = max(10, min(WIDTH - 10, x))
        y = max(10, min(HEIGHT - 10, y))
        vertices.append([x, y])
        
    return np.array(vertices, dtype=np.int32)

def init_scene(preset="default"):
    """
    Sahneyi başlatır. Engelleri tanımlar ve bunlardan kenar ve köşe listelerini çıkarır.
    """
    global obstacles, scene_edges, scene_vertices
    obstacles = []
    
    if preset == "default":
        # 1. Dikdörtgen Engel (Orta Sol)
        obstacles.append(np.array([[150, 150], [250, 150], [250, 280], [150, 280]], dtype=np.int32))
        
        # 2. Üçgen Engel (Sağ Üst)
        obstacles.append(np.array([[550, 100], [680, 200], [500, 220]], dtype=np.int32))
        
        # 3. Beşgen Engel (Sağ Alt)
        obstacles.append(np.array([[550, 400], [650, 380], [700, 480], [600, 530], [500, 470]], dtype=np.int32))
        
        # 4. Yıldız/Çokgen Engel (Sol Alt)
        obstacles.append(np.array([[120, 430], [240, 380], [260, 480], [180, 520], [100, 490]], dtype=np.int32))
        
        # 5. Küçük Merkez Engel
        obstacles.append(np.array([[380, 320], [440, 320], [440, 380], [380, 380]], dtype=np.int32))
        
    elif preset == "random":
        attempts = 0
        while len(obstacles) < 6 and attempts < 100:
            cx = random.randint(100, WIDTH - 100)
            cy = random.randint(100, HEIGHT - 100)
            
            if math.hypot(cx - target_x, cy - target_y) < 120:
                attempts += 1
                continue
                
            num_v = random.randint(3, 6)
            poly = generate_random_polygon(cx, cy, num_v, 25, 70)
            
            overlap = False
            for obs in obstacles:
                obs_center = np.mean(obs, axis=0)
                if math.hypot(cx - obs_center[0], cy - obs_center[1]) < 130:
                    overlap = True
                    break
            
            if not overlap:
                obstacles.append(poly)
            attempts += 1

    scene_edges = []
    scene_vertices = []
    
    corners = [(0, 0), (WIDTH, 0), (WIDTH, HEIGHT), (0, HEIGHT)]
    for i in range(4):
        scene_edges.append((corners[i], corners[(i + 1) % 4]))
        scene_vertices.append(corners[i])
        
    for poly in obstacles:
        n = len(poly)
        for i in range(n):
            p1 = (int(poly[i][0]), int(poly[i][1]))
            p2 = (int(poly[(i + 1) % n][0]), int(poly[(i + 1) % n][1]))
            scene_edges.append((p1, p2))
            scene_vertices.append(p1)
            
    scene_vertices = list(set(scene_vertices))

# ==========================================
# MATEMATİKSEL KESİŞİM VE IŞIN İZLEME
# ==========================================

def ray_segment_intersection(ray_origin, ray_dir, seg_start, seg_end):
    """
    Verilen ışın ile doğru parçasının kesişim noktasını parametrik olarak hesaplar.
    Geriye kesişim parametresi 't'yi döndürür.
    """
    ax, ay = ray_origin
    dx, dy = ray_dir
    
    cx, cy = seg_start
    dx_seg = seg_end[0] - cx
    dy_seg = seg_end[1] - cy
    
    denom = dx * dy_seg - dy * dx_seg
    if abs(denom) < 1e-9:
        return None
        
    cax = cx - ax
    cay = cy - ay
    
    t = (cax * dy_seg - cay * dx_seg) / denom
    u = (cax * dy - cay * dx) / denom
    
    if t >= 0 and 0.0 <= u <= 1.0:
        return t
    return None

def cast_rays(lx, ly):
    """
    Tüm benzersiz ışın açılarının listesini sıralı olarak döndürür.
    """
    angles = []
    for vx, vy in scene_vertices:
        angle = math.atan2(vy - ly, vx - lx)
        angles.append(angle)
        angles.append(angle - 0.0001)
        angles.append(angle + 0.0001)
        
    angles = list(set(angles))
    angles.sort()
    return angles

def compute_visibility_polygon(lx, ly):
    """
    Tüm ışınların en yakın kesişim noktalarını bulur ve görünürlük poligonunu oluşturur.
    """
    angles = cast_rays(lx, ly)
    polygon_points = []
    
    for angle in angles:
        dx = math.cos(angle)
        dy = math.sin(angle)
        ray_dir = (dx, dy)
        
        min_t = float('inf')
        closest_point = None
        
        for seg_start, seg_end in scene_edges:
            t = ray_segment_intersection((lx, ly), ray_dir, seg_start, seg_end)
            if t is not None and t < min_t:
                min_t = t
                closest_point = (int(lx + t * dx), int(ly + t * dy))
                
        if closest_point is not None:
            polygon_points.append(closest_point)
            
    return np.array(polygon_points, dtype=np.int32)

# ==========================================
# RENDER MOTORU VE GÖRSEL EFEKTLER
# ==========================================

def is_light_inside_obstacle(lx, ly):
    """
    Işık kaynağının herhangi bir engelin içinde olup olmadığını kontrol eder.
    """
    for obs in obstacles:
        dist = cv2.pointPolygonTest(obs, (float(lx), float(ly)), False)
        if dist >= 0:
            return True
    return False

def draw_radial_light_mask(lx, ly, visibility_poly):
    """
    Işık kaynağı merkezli, görünürlük poligonuyla sınırlanmış gradyan maske oluşturur.
    """
    mask = np.zeros((HEIGHT, WIDTH), dtype=np.uint8)
    if len(visibility_poly) > 0:
        cv2.fillPoly(mask, [visibility_poly], 255)
        
    y, x = np.ogrid[:HEIGHT, :WIDTH]
    dist_sq = (x - lx)**2 + (y - ly)**2
    
    max_radius = 550.0
    dist = np.sqrt(dist_sq)
    
    intensity = np.clip(1.0 - (dist / max_radius), 0, 1)
    intensity = intensity ** 1.3
    
    gradient = (intensity * 255).astype(np.uint8)
    light_intensity = cv2.bitwise_and(gradient, mask)
    
    return light_intensity

def render_frame():
    """
    Ekrandaki tüm bileşenleri (ışık, engeller, partiküller, HUD) çizerek kareyi oluşturur.
    """
    global light_x, light_y
    theme = COLOR_THEMES[color_theme_idx]
    
    # Yumuşak geçişli ışık takibi (Smoothing)
    if enable_smoothing:
        light_x = int(light_x + 0.15 * (target_x - light_x))
        light_y = int(light_y + 0.15 * (target_y - light_y))
    else:
        light_x, light_y = target_x, target_y
        
    canvas = np.zeros((HEIGHT, WIDTH, 3), dtype=np.uint8)
    canvas[:] = theme["ambient"]
    
    inside_obstacle = is_light_inside_obstacle(light_x, light_y)
    light_intensity = None
    
    if not inside_obstacle:
        if shadow_mode == 2:
            # 5-noktalı fiziksel alan ışığı simülasyonu
            sample_offsets = [
                (0, 0),
                (-8, 0), (8, 0),
                (0, -8), (0, 8)
            ]
            accumulated_intensity = np.zeros((HEIGHT, WIDTH), dtype=np.float32)
            
            for ox, oy in sample_offsets:
                slx = max(0, min(WIDTH - 1, light_x + ox))
                sly = max(0, min(HEIGHT - 1, light_y + oy))
                poly = compute_visibility_polygon(slx, sly)
                intens = draw_radial_light_mask(slx, sly, poly)
                accumulated_intensity += intens
                
            light_intensity = (accumulated_intensity / len(sample_offsets)).astype(np.uint8)
            
        else:
            poly = compute_visibility_polygon(light_x, light_y)
            light_intensity = draw_radial_light_mask(light_x, light_y, poly)
            if shadow_mode == 1:
                light_intensity = cv2.GaussianBlur(light_intensity, (25, 25), 0)
                
        # Işık katmanını birleştir
        light_layer = np.zeros_like(canvas)
        light_layer[:] = theme["light"]
        
        alpha = light_intensity[:, :, np.newaxis] / 255.0
        canvas = (canvas * (1.0 - alpha) + light_layer * alpha).astype(np.uint8)
        
        if show_rays:
            poly = compute_visibility_polygon(light_x, light_y)
            for pt in poly:
                cv2.line(canvas, (light_x, light_y), (int(pt[0]), int(pt[1])), (0, 80, 100), 1, cv2.LINE_AA)
                
        # SÜSLEME: Toz bulutu partikülleri çiz (Işık durumuna göre)
        update_and_draw_particles(canvas, light_intensity, theme)
        
    # SÜSLEME: Sinematik Vignette efekti uygula
    draw_vignette(canvas)
    
    # ENGELLERİN (OBSTACLES) ÇİZİLMESİ
    for obs in obstacles:
        cv2.fillPoly(canvas, [obs], theme["obstacle"])
        border_color = (0, 0, 255) if inside_obstacle else theme["border"]
        cv2.polylines(canvas, [obs], True, border_color, 2, cv2.LINE_AA)
        
    # IŞIK KAYNAĞININ ÇİZİLMESİ
    if inside_obstacle:
        # Kırmızı parıldayan hata halkası
        cv2.circle(canvas, (light_x, light_y), 15, (0, 0, 50), -1)
        cv2.circle(canvas, (light_x, light_y), 8, (0, 0, 255), -1, cv2.LINE_AA)
        cv2.circle(canvas, (light_x, light_y), 2, (255, 255, 255), -1, cv2.LINE_AA)
        
        text = "ISIK ENGEL ICINDE!"
        t_size = cv2.getTextSize(text, cv2.FONT_HERSHEY_SIMPLEX, 0.6, 2)[0]
        tx = light_x - t_size[0] // 2
        ty = light_y - 20
        cv2.putText(canvas, text, (tx, ty), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 0, 255), 2, cv2.LINE_AA)
    else:
        glow_r1 = 18
        glow_r2 = 10
        
        light_color = theme["light"]
        cv2.circle(canvas, (light_x, light_y), glow_r1, (light_color[0], light_color[1], light_color[2]), -1)
        cv2.circle(canvas, (light_x, light_y), glow_r2, (255, 255, 255), -1, cv2.LINE_AA)
        cv2.circle(canvas, (light_x, light_y), 4, (255, 255, 255), -1, cv2.LINE_AA)

    return canvas

# ==========================================
# INTERAKTİF HUD VE KONTROL PANELİ
# ==========================================

def draw_hud(canvas, fps, calc_time_ms):
    """
    Ekranın sol üst köşesine şık, yarı saydam bir bilgi ve kontrol paneli çizer.
    """
    if not show_hud:
        return
        
    hud_w, hud_h = 300, 275
    hud_overlay = canvas.copy()
    
    cv2.rectangle(hud_overlay, (10, 10), (10 + hud_w, 10 + hud_h), (5, 5, 5), -1)
    cv2.addWeighted(hud_overlay, 0.82, canvas, 0.18, 0, canvas)
    
    theme = COLOR_THEMES[color_theme_idx]
    cv2.rectangle(canvas, (10, 10), (10 + hud_w, 10 + hud_h), theme["border"], 1, cv2.LINE_AA)
    
    cv2.putText(canvas, "2B ISIN IZLEME SIMULASYONU", (20, 32), cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 1, cv2.LINE_AA)
    cv2.line(canvas, (20, 42), (10 + hud_w - 10, 42), (100, 100, 100), 1)
    
    shadow_names = ["Sert Golge", "Bulanik Golge (Blur)", "Fiziksel Alan Isigi (Soft)"]
    stats = [
        f"FPS: {fps:.1f}",
        f"Hesaplama Suresi: {calc_time_ms:.2f} ms",
        f"Isik Konumu: ({light_x}, {light_y})",
        f"Golge Modu: {shadow_names[shadow_mode]}",
        f"Tema: {theme['name']}",
        f"Isin Cizgileri: {'ACIK' if show_rays else 'KAPALI'}",
        f"Toz Partikulleri: {'ACIK' if enable_particles else 'KAPALI'}",
        f"Yumusak Fare Takibi: {'ACIK' if enable_smoothing else 'KAPALI'}"
    ]
    
    y_offset = 62
    for stat in stats:
        cv2.putText(canvas, stat, (20, y_offset), cv2.FONT_HERSHEY_SIMPLEX, 0.4, (200, 200, 200), 1, cv2.LINE_AA)
        y_offset += 17
        
    cv2.line(canvas, (20, y_offset - 6), (10 + hud_w - 10, y_offset - 6), (100, 100, 100), 1)
    
    controls = [
        "S : Golge Modunu Degistir (0-1-2)",
        "V : Isin Cizgilerini Ac/Kapat",
        "R : Yeni Engeller Uret (Random)",
        "C : Renk Temasini Degistir",
        "P : Toz Bulutunu Ac/Kapat (Particles)",
        "F : Yumusak Fare Takibini Ac/Kapat",
        "H : HUD Bilgi Panelini Gizle",
        "Q : Simulasyondan Cik"
    ]
    
    for ctrl in controls:
        cv2.putText(canvas, ctrl, (20, y_offset + 5), cv2.FONT_HERSHEY_SIMPLEX, 0.33, (140, 180, 200), 1, cv2.LINE_AA)
        y_offset += 15

# ==========================================
# ANA ÇALIŞMA DÖNGÜSÜ
# ==========================================

def mouse_callback(event, x, y, flags, param):
    """
    Fare hareketlerini yakalayarak hedef koordinatları günceller.
    """
    global target_x, target_y
    if event == cv2.EVENT_MOUSEMOVE:
        target_x = max(0, min(WIDTH - 1, x))
        target_y = max(0, min(HEIGHT - 1, y))

def main_loop():
    """
    Ana simülasyon döngüsü.
    """
    global shadow_mode, show_rays, show_hud, color_theme_idx, enable_particles, enable_smoothing
    
    cv2.namedWindow(TITLE, cv2.WINDOW_AUTOSIZE)
    cv2.setMouseCallback(TITLE, mouse_callback)
    
    init_scene("default")
    init_particles()
    
    prev_frame_time = time.time()
    fps = 0.0
    calc_time_ms = 0.0
    
    print("====================================================")
    print(" 2D Raycasting & Dynamic Shadow Simulation Started!")
    print(" Süslemeler Aktif Edildi: Partiküller, Lerp Geçiş, Vignette")
    print("====================================================")
    
    while True:
        start_calc = time.time()
        
        frame = render_frame()
        calc_time_ms = (time.time() - start_calc) * 1000.0
        
        current_time = time.time()
        time_diff = current_time - prev_frame_time
        prev_frame_time = current_time
        if time_diff > 0:
            current_fps = 1.0 / time_diff
            fps = 0.9 * fps + 0.1 * current_fps
            
        draw_hud(frame, fps, calc_time_ms)
        cv2.imshow(TITLE, frame)
        
        key = cv2.waitKey(1) & 0xFF
        
        if key == ord('q') or key == ord('Q') or key == 27:
            break
        elif key == ord('s') or key == ord('S'):
            shadow_mode = (shadow_mode + 1) % 3
            print(f"[BILGI] Golge Modu: {shadow_mode}")
        elif key == ord('v') or key == ord('V'):
            show_rays = not show_rays
            print(f"[BILGI] Isin Cizgileri: {show_rays}")
        elif key == ord('r') or key == ord('R'):
            init_scene("random")
            print("[BILGI] Engeller yenilendi.")
        elif key == ord('c') or key == ord('C'):
            color_theme_idx = (color_theme_idx + 1) % len(COLOR_THEMES)
            print(f"[BILGI] Renk Temasi: {COLOR_THEMES[color_theme_idx]['name']}")
        elif key == ord('p') or key == ord('P'):
            enable_particles = not enable_particles
            print(f"[BILGI] Partikuller: {enable_particles}")
        elif key == ord('f') or key == ord('F'):
            enable_smoothing = not enable_smoothing
            print(f"[BILGI] Yumusak Takip: {enable_smoothing}")
        elif key == ord('h') or key == ord('H'):
            show_hud = not show_hud
            
    cv2.destroyAllWindows()

if __name__ == "__main__":
    main_loop()
