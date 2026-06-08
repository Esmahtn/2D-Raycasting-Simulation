// =====================================================================
//  2B Isin Izleme ve Dinamik Golge Simulasyonu  (C++ / OpenGL surumu)
//  Python (OpenCV/NumPy) orijinalinin GLFW + Legacy OpenGL portu.
//
//  Esma Hatun Akbulut - 032190085
//  Mehmet Aykut YAR    - 032290030
// =====================================================================

#include <GLFW/glfw3.h>

#include "stb_easy_font.h"

#include <vector>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <algorithm>
#include <random>
#include <set>
#include <chrono>

// ==========================================
// AYARLAR VE GLOBAL DEGISKENLER
// ==========================================
static const int   WIDTH  = 800;
static const int   HEIGHT = 600;
static const char* TITLE  = "2B Isin Izleme ve Dinamik Golge Simulasyonu (C++/OpenGL)";

static const double PI = 3.14159265358979323846;

// Isik kaynagi konumu ve yumusak gecis hedefi
static double light_x = WIDTH / 2.0,  light_y = HEIGHT / 2.0;
static double target_x = WIDTH / 2.0, target_y = HEIGHT / 2.0;

// Kontrol degiskenleri
// shadow_mode: 0 = Sert Golge, 1 = Bulanik Golge, 2 = Fiziksel Alan Isigi (Yumusak)
static int  shadow_mode      = 2;
static bool show_rays        = false;
static bool show_hud         = true;
static int  color_theme_idx  = 0;
static bool enable_particles = true;
static bool enable_smoothing = true;

static const double MAX_RADIUS = 550.0;

// ==========================================
// VERI YAPILARI
// ==========================================
struct Vec2 { double x, y; };

struct Edge { Vec2 a, b; };

struct Theme {
    const char* name;
    float light[3];     // RGB 0-255
    float ambient[3];
    float obstacle[3];
    float border[3];
};

// Renk temalari (OpenGL icin RGB; orijinal OpenCV BGR'den cevrildi)
static const Theme COLOR_THEMES[] = {
    { "Kehribar Altini (Warm)", {255,220,150}, {20,10,15}, {40,50,60}, {255,180,0} },
    { "Siberpunk (Neon)",       {200,100,255}, {15,10,20}, {60,30,50}, {0,255,255} },
    { "Zumrut Yesili (Matrix)", {150,255,150}, {10,20,10}, {30,50,30}, {0,255,0}   },
    { "Buz Mavisi (Arctic)",    {170,230,255}, {10,15,20}, {50,45,40}, {100,200,255} },
    { "Klasik Beyaz (Studio)",  {255,255,255}, {15,15,15}, {40,40,40}, {200,200,200} },
};
static const int NUM_THEMES = sizeof(COLOR_THEMES) / sizeof(COLOR_THEMES[0]);

// Sahne
static std::vector<std::vector<Vec2>> obstacles;
static std::vector<Edge>              scene_edges;
static std::vector<Vec2>              scene_vertices;

// Partikuller: x,y,vx,vy,size,glow,alpha
struct Particle { double x, y, vx, vy, size, glow, alpha; };
static std::vector<Particle> particles;
static const int NUM_PARTICLES = 120;

// Rastgelelik
static std::mt19937 rng(1234);
static double frand(double a, double b) {
    std::uniform_real_distribution<double> d(a, b);
    return d(rng);
}
static int irand(int a, int b) {
    std::uniform_int_distribution<int> d(a, b);
    return d(rng);
}

// Zaman
static double now_seconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// ==========================================
// SUSLEME: PARTIKULLER
// ==========================================
static void init_particles() {
    particles.clear();
    for (int i = 0; i < NUM_PARTICLES; ++i) {
        particles.push_back({
            frand(0, WIDTH),
            frand(0, HEIGHT),
            frand(-0.3, 0.3),
            frand(-0.6, -0.1),
            frand(1.0, 3.0),
            frand(1.0, 3.0),
            frand(0.1, 1.0)
        });
    }
}

// ==========================================
// SAHNE VE ENGEL YONETIMI
// ==========================================
static std::vector<Vec2> generate_random_polygon(double cx, double cy, int n,
                                                  double rmin, double rmax) {
    std::vector<double> angles;
    for (int i = 0; i < n; ++i) angles.push_back(frand(0, 2 * PI));
    std::sort(angles.begin(), angles.end());

    std::vector<Vec2> verts;
    for (double a : angles) {
        double r = frand(rmin, rmax);
        double x = cx + r * std::cos(a);
        double y = cy + r * std::sin(a);
        x = std::max(10.0, std::min((double)WIDTH - 10, x));
        y = std::max(10.0, std::min((double)HEIGHT - 10, y));
        verts.push_back({x, y});
    }
    return verts;
}

static void init_scene(const std::string& preset) {
    obstacles.clear();

    if (preset == "default") {
        obstacles.push_back({{150,150},{250,150},{250,280},{150,280}});
        obstacles.push_back({{550,100},{680,200},{500,220}});
        obstacles.push_back({{550,400},{650,380},{700,480},{600,530},{500,470}});
        obstacles.push_back({{120,430},{240,380},{260,480},{180,520},{100,490}});
        obstacles.push_back({{380,320},{440,320},{440,380},{380,380}});
    } else { // "random"
        int attempts = 0;
        while ((int)obstacles.size() < 6 && attempts < 100) {
            double cx = irand(100, WIDTH - 100);
            double cy = irand(100, HEIGHT - 100);

            if (std::hypot(cx - target_x, cy - target_y) < 120) { attempts++; continue; }

            int nv = irand(3, 6);
            std::vector<Vec2> poly = generate_random_polygon(cx, cy, nv, 25, 70);

            bool overlap = false;
            for (auto& obs : obstacles) {
                double mx = 0, my = 0;
                for (auto& p : obs) { mx += p.x; my += p.y; }
                mx /= obs.size(); my /= obs.size();
                if (std::hypot(cx - mx, cy - my) < 130) { overlap = true; break; }
            }
            if (!overlap) obstacles.push_back(poly);
            attempts++;
        }
    }

    // Kenar ve kose listelerini olustur
    scene_edges.clear();
    scene_vertices.clear();

    Vec2 corners[4] = {{0,0},{(double)WIDTH,0},{(double)WIDTH,(double)HEIGHT},{0,(double)HEIGHT}};
    for (int i = 0; i < 4; ++i) {
        scene_edges.push_back({corners[i], corners[(i + 1) % 4]});
        scene_vertices.push_back(corners[i]);
    }

    for (auto& poly : obstacles) {
        int n = (int)poly.size();
        for (int i = 0; i < n; ++i) {
            Vec2 p1 = poly[i];
            Vec2 p2 = poly[(i + 1) % n];
            scene_edges.push_back({p1, p2});
            scene_vertices.push_back(p1);
        }
    }

    // Benzersiz kose noktalari
    std::sort(scene_vertices.begin(), scene_vertices.end(),
              [](const Vec2& a, const Vec2& b){
                  return a.x < b.x || (a.x == b.x && a.y < b.y);
              });
    scene_vertices.erase(std::unique(scene_vertices.begin(), scene_vertices.end(),
              [](const Vec2& a, const Vec2& b){ return a.x == b.x && a.y == b.y; }),
              scene_vertices.end());
}

// ==========================================
// MATEMATIKSEL KESISIM VE ISIN IZLEME
// ==========================================
// Isin (origin + t*dir) ile segment kesisimi; t parametresini dondurur (yoksa -1).
static double ray_segment_intersection(double ax, double ay, double dx, double dy,
                                        const Vec2& s, const Vec2& e) {
    double dxs = e.x - s.x;
    double dys = e.y - s.y;

    double denom = dx * dys - dy * dxs;
    if (std::fabs(denom) < 1e-9) return -1.0;

    double cax = s.x - ax;
    double cay = s.y - ay;

    double t = (cax * dys - cay * dxs) / denom;
    double u = (cax * dy  - cay * dx ) / denom;

    if (t >= 0 && u >= 0.0 && u <= 1.0) return t;
    return -1.0;
}

// Tum benzersiz isin acilarini sirali dondurur (kose +/- epsilon).
static std::vector<double> cast_rays(double lx, double ly) {
    std::vector<double> angles;
    angles.reserve(scene_vertices.size() * 3);
    for (auto& v : scene_vertices) {
        double a = std::atan2(v.y - ly, v.x - lx);
        angles.push_back(a);
        angles.push_back(a - 0.0001);
        angles.push_back(a + 0.0001);
    }
    std::sort(angles.begin(), angles.end());
    angles.erase(std::unique(angles.begin(), angles.end()), angles.end());
    return angles;
}

// Gorunurluk poligonu: her isin icin en yakin kesisim noktasi.
static std::vector<Vec2> compute_visibility_polygon(double lx, double ly) {
    std::vector<double> angles = cast_rays(lx, ly);
    std::vector<Vec2> poly;
    poly.reserve(angles.size());

    for (double a : angles) {
        double dx = std::cos(a);
        double dy = std::sin(a);

        double min_t = 1e18;
        bool hit = false;
        for (auto& ed : scene_edges) {
            double t = ray_segment_intersection(lx, ly, dx, dy, ed.a, ed.b);
            if (t >= 0 && t < min_t) { min_t = t; hit = true; }
        }
        if (hit) poly.push_back({lx + min_t * dx, ly + min_t * dy});
    }
    return poly;
}

// Nokta bir cokgenin icinde mi (ray-casting algoritmasi).
static bool point_in_polygon(const std::vector<Vec2>& poly, double px, double py) {
    bool inside = false;
    int n = (int)poly.size();
    for (int i = 0, j = n - 1; i < n; j = i++) {
        double xi = poly[i].x, yi = poly[i].y;
        double xj = poly[j].x, yj = poly[j].y;
        bool intersect = ((yi > py) != (yj > py)) &&
                         (px < (xj - xi) * (py - yi) / (yj - yi + 1e-12) + xi);
        if (intersect) inside = !inside;
    }
    return inside;
}

static bool is_light_inside_obstacle(double lx, double ly) {
    for (auto& obs : obstacles)
        if (point_in_polygon(obs, lx, ly)) return true;
    return false;
}

// Radyal yogunluk: I = clip(1 - d/R, 0, 1)^1.3
static double radial_intensity(double dist) {
    double i = 1.0 - dist / MAX_RADIUS;
    if (i < 0) i = 0; else if (i > 1) i = 1;
    return std::pow(i, 1.3);
}

// ==========================================
// RENDER YARDIMCILARI (Legacy OpenGL)
// ==========================================
static void set_clear_color(const float c[3]) {
    glClearColor(c[0] / 255.f, c[1] / 255.f, c[2] / 255.f, 1.f);
}

// Gorunurluk poligonunu, isik merkezli radyal gradyanli ucgen yelpazesi olarak ciz.
static void draw_light_fan(double lx, double ly, const std::vector<Vec2>& poly,
                           const float lightCol[3], float alphaScale) {
    if (poly.size() < 2) return;
    float r = lightCol[0] / 255.f, g = lightCol[1] / 255.f, b = lightCol[2] / 255.f;

    glBegin(GL_TRIANGLE_FAN);
    // Merkez: tam parlaklik
    glColor4f(r, g, b, 1.0f * alphaScale);
    glVertex2d(lx, ly);
    // Sinir noktalari: uzakliga gore sonen alpha
    for (size_t i = 0; i <= poly.size(); ++i) {
        const Vec2& p = poly[i % poly.size()];
        double d = std::hypot(p.x - lx, p.y - ly);
        float a = (float)radial_intensity(d) * alphaScale;
        glColor4f(r, g, b, a);
        glVertex2d(p.x, p.y);
    }
    glEnd();
}

static void draw_filled_polygon(const std::vector<Vec2>& poly, const float col[3], float a = 1.f) {
    glColor4f(col[0] / 255.f, col[1] / 255.f, col[2] / 255.f, a);
    glBegin(GL_TRIANGLE_FAN);
    for (auto& p : poly) glVertex2d(p.x, p.y);
    glEnd();
}

static void draw_polygon_outline(const std::vector<Vec2>& poly, const float col[3], float width) {
    glColor4f(col[0] / 255.f, col[1] / 255.f, col[2] / 255.f, 1.f);
    glLineWidth(width);
    glBegin(GL_LINE_LOOP);
    for (auto& p : poly) glVertex2d(p.x, p.y);
    glEnd();
}

static void draw_circle(double cx, double cy, double r, float cr, float cg, float cb, float ca) {
    glColor4f(cr, cg, cb, ca);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2d(cx, cy);
    const int seg = 32;
    for (int i = 0; i <= seg; ++i) {
        double a = 2 * PI * i / seg;
        glVertex2d(cx + r * std::cos(a), cy + r * std::sin(a));
    }
    glEnd();
}

// Sinematik vignette: carpma harmanlama ile radyal karartma (grid mesh).
static void draw_vignette() {
    glBlendFunc(GL_ZERO, GL_SRC_COLOR);
    const int GX = 24, GY = 18;
    double cx = WIDTH / 2.0, cy = HEIGHT / 2.0;
    double max_dist_sq = cx * cx + cy * cy;

    for (int j = 0; j < GY; ++j) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= GX; ++i) {
            for (int k = 0; k < 2; ++k) {
                int jj = j + k;
                double x = (double)i / GX * WIDTH;
                double y = (double)jj / GY * HEIGHT;
                double dsq = (x - cx) * (x - cx) + (y - cy) * (y - cy);
                double v = 1.0 - 0.55 * (dsq / max_dist_sq);
                if (v < 0) v = 0;
                glColor3d(v, v, v);
                glVertex2d(x, y);
            }
        }
        glEnd();
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// Toz partikullerini guncelle ve isiga gore aydinlatip ciz.
static void update_and_draw_particles(double lx, double ly,
                                       const std::vector<Vec2>& vis_poly,
                                       const Theme& theme) {
    if (!enable_particles) return;
    double t = now_seconds();

    glPointSize(1.0f);
    for (auto& p : particles) {
        p.x = std::fmod(p.x + p.vx + 0.1 * std::sin(t + p.y * 0.05) + WIDTH, (double)WIDTH);
        p.y = std::fmod(p.y + p.vy + HEIGHT, (double)HEIGHT);

        // Bu noktanin aydinlanmasi: gorunurluk poligonunun icindeyse radyal yogunluk
        if (!point_in_polygon(vis_poly, p.x, p.y)) continue;
        double d = std::hypot(p.x - lx, p.y - ly);
        double factor = radial_intensity(d);
        if (factor < 0.04) continue;

        double pulse = 0.6 + 0.4 * std::sin(t * p.glow + p.x);
        float alpha = (float)(factor * pulse);

        float r = (theme.light[0] * 0.7f + 255 * 0.3f) / 255.f;
        float g = (theme.light[1] * 0.7f + 255 * 0.3f) / 255.f;
        float b = (theme.light[2] * 0.7f + 255 * 0.3f) / 255.f;

        double sz = std::max(1.0, p.glow);
        draw_circle(p.x, p.y, sz, r, g, b, alpha);
    }
}

// ==========================================
// HUD METIN CIZIMI (stb_easy_font)
// ==========================================
static void draw_text(float x, float y, const char* text, float r, float g, float b, float scale = 1.f) {
    static char buffer[60000];
    int num_quads = stb_easy_font_print(0, 0, (char*)text, nullptr, buffer, sizeof(buffer));

    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(scale, scale, 1.f);
    glColor3f(r, g, b);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 16, buffer);
    glDrawArrays(GL_QUADS, 0, num_quads * 4);
    glDisableClientState(GL_VERTEX_ARRAY);
    glPopMatrix();
}

static void draw_hud(double fps, double calc_ms) {
    if (!show_hud) return;
    const Theme& theme = COLOR_THEMES[color_theme_idx];

    int hud_w = 320, hud_h = 300;
    // Yari saydam arka plan
    glColor4f(0.02f, 0.02f, 0.02f, 0.82f);
    glBegin(GL_QUADS);
    glVertex2i(10, 10); glVertex2i(10 + hud_w, 10);
    glVertex2i(10 + hud_w, 10 + hud_h); glVertex2i(10, 10 + hud_h);
    glEnd();

    // Cerceve
    draw_polygon_outline({{10,10},{(double)(10+hud_w),10},
                          {(double)(10+hud_w),(double)(10+hud_h)},{10,(double)(10+hud_h)}},
                         theme.border, 1.f);

    draw_text(20, 26, "2B ISIN IZLEME SIMULASYONU (C++/OpenGL)", 1,1,1, 1.2f);

    const char* shadow_names[] = {"Sert Golge", "Bulanik Golge (Blur)", "Fiziksel Alan Isigi (Soft)"};
    char buf[128];
    float y = 50;
    auto line = [&](const char* s, float cr, float cg, float cb, float sc){
        draw_text(20, y, s, cr, cg, cb, sc); y += 17;
    };

    snprintf(buf, sizeof(buf), "FPS: %.1f", fps);                         line(buf, .8f,.8f,.8f,1.f);
    snprintf(buf, sizeof(buf), "Hesaplama Suresi: %.2f ms", calc_ms);     line(buf, .8f,.8f,.8f,1.f);
    snprintf(buf, sizeof(buf), "Isik Konumu: (%d, %d)", (int)light_x, (int)light_y); line(buf,.8f,.8f,.8f,1.f);
    snprintf(buf, sizeof(buf), "Golge Modu: %s", shadow_names[shadow_mode]); line(buf,.8f,.8f,.8f,1.f);
    snprintf(buf, sizeof(buf), "Tema: %s", theme.name);                   line(buf,.8f,.8f,.8f,1.f);
    snprintf(buf, sizeof(buf), "Isin Cizgileri: %s", show_rays?"ACIK":"KAPALI"); line(buf,.8f,.8f,.8f,1.f);
    snprintf(buf, sizeof(buf), "Toz Partikulleri: %s", enable_particles?"ACIK":"KAPALI"); line(buf,.8f,.8f,.8f,1.f);
    snprintf(buf, sizeof(buf), "Yumusak Fare Takibi: %s", enable_smoothing?"ACIK":"KAPALI"); line(buf,.8f,.8f,.8f,1.f);

    y += 6;
    const char* controls[] = {
        "S : Golge Modunu Degistir (0-1-2)",
        "V : Isin Cizgilerini Ac/Kapat",
        "R : Yeni Engeller Uret (Random)",
        "C : Renk Temasini Degistir",
        "P : Toz Bulutunu Ac/Kapat",
        "F : Yumusak Fare Takibini Ac/Kapat",
        "H : HUD Panelini Gizle",
        "Q / ESC : Cikis"
    };
    for (auto c : controls) { draw_text(20, y, c, 0.55f, 0.70f, 0.78f, 0.9f); y += 15; }
}

// ==========================================
// ANA RENDER
// ==========================================
static void render_frame(double fps, double calc_ms) {
    const Theme& theme = COLOR_THEMES[color_theme_idx];

    // Yumusak isik takibi (LERP)
    if (enable_smoothing) {
        light_x += 0.15 * (target_x - light_x);
        light_y += 0.15 * (target_y - light_y);
    } else {
        light_x = target_x; light_y = target_y;
    }

    set_clear_color(theme.ambient);
    glClear(GL_COLOR_BUFFER_BIT);

    bool inside = is_light_inside_obstacle(light_x, light_y);
    std::vector<Vec2> vis_poly;

    if (!inside) {
        vis_poly = compute_visibility_polygon(light_x, light_y);

        if (shadow_mode == 2) {
            // 5 noktali fiziksel alan isigi (penumbra icin coklu ornekleme)
            const double off[5][2] = {{0,0},{-8,0},{8,0},{0,-8},{0,8}};
            for (auto& o : off) {
                double sx = std::max(0.0, std::min((double)WIDTH - 1, light_x + o[0]));
                double sy = std::max(0.0, std::min((double)HEIGHT - 1, light_y + o[1]));
                std::vector<Vec2> p = compute_visibility_polygon(sx, sy);
                draw_light_fan(sx, sy, p, theme.light, 0.5f);
            }
        } else if (shadow_mode == 1) {
            // Bulanik golge: ana yelpaze + jitterli dusuk-alpha kopyalar (blur taklidi)
            draw_light_fan(light_x, light_y, vis_poly, theme.light, 1.0f);
            const double jit[4][2] = {{-6,-6},{6,-6},{-6,6},{6,6}};
            for (auto& o : jit) {
                std::vector<Vec2> p = compute_visibility_polygon(light_x + o[0], light_y + o[1]);
                draw_light_fan(light_x + o[0], light_y + o[1], p, theme.light, 0.35f);
            }
        } else {
            // Sert golge
            draw_light_fan(light_x, light_y, vis_poly, theme.light, 1.0f);
        }

        // Isin cizgileri
        if (show_rays) {
            glColor4f(0.4f, 0.32f, 0.0f, 0.6f);
            glLineWidth(1.f);
            glBegin(GL_LINES);
            for (auto& p : vis_poly) {
                glVertex2d(light_x, light_y);
                glVertex2d(p.x, p.y);
            }
            glEnd();
        }

        // Toz partikulleri
        update_and_draw_particles(light_x, light_y, vis_poly, theme);
    }

    // Sinematik vignette (engellerden once)
    draw_vignette();

    // Engeller
    for (auto& obs : obstacles) {
        draw_filled_polygon(obs, theme.obstacle, 1.f);
        if (inside) { float red[3] = {255,0,0}; draw_polygon_outline(obs, red, 2.f); }
        else draw_polygon_outline(obs, theme.border, 2.f);
    }

    // Isik kaynagi
    if (inside) {
        draw_circle(light_x, light_y, 15, 0.2f, 0, 0, 1);
        draw_circle(light_x, light_y, 8,  1, 0, 0, 1);
        draw_circle(light_x, light_y, 2,  1, 1, 1, 1);
        draw_text((float)(light_x - 70), (float)(light_y - 24), "ISIK ENGEL ICINDE!", 1, 0.1f, 0.1f, 1.3f);
    } else {
        const float* lc = theme.light;
        draw_circle(light_x, light_y, 18, lc[0]/255.f, lc[1]/255.f, lc[2]/255.f, 0.9f);
        draw_circle(light_x, light_y, 10, 1, 1, 1, 1);
        draw_circle(light_x, light_y, 4,  1, 1, 1, 1);
    }

    draw_hud(fps, calc_ms);
}

// ==========================================
// GIRDI (GLFW callback'leri)
// ==========================================
static void cursor_callback(GLFWwindow*, double x, double y) {
    target_x = std::max(0.0, std::min((double)WIDTH - 1, x));
    target_y = std::max(0.0, std::min((double)HEIGHT - 1, y));
}

static void key_callback(GLFWwindow* win, int key, int, int action, int) {
    if (action != GLFW_PRESS) return;
    switch (key) {
        case GLFW_KEY_Q:
        case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(win, GLFW_TRUE); break;
        case GLFW_KEY_S: shadow_mode = (shadow_mode + 1) % 3;
                         printf("[BILGI] Golge Modu: %d\n", shadow_mode); break;
        case GLFW_KEY_V: show_rays = !show_rays; break;
        case GLFW_KEY_R: init_scene("random"); printf("[BILGI] Engeller yenilendi.\n"); break;
        case GLFW_KEY_C: color_theme_idx = (color_theme_idx + 1) % NUM_THEMES;
                         printf("[BILGI] Renk Temasi: %s\n", COLOR_THEMES[color_theme_idx].name); break;
        case GLFW_KEY_P: enable_particles = !enable_particles; break;
        case GLFW_KEY_F: enable_smoothing = !enable_smoothing; break;
        case GLFW_KEY_H: show_hud = !show_hud; break;
        default: break;
    }
}

// ==========================================
// ANA
// ==========================================
int main() {
    if (!glfwInit()) { fprintf(stderr, "GLFW baslatilamadi!\n"); return -1; }

    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    GLFWwindow* window = glfwCreateWindow(WIDTH, HEIGHT, TITLE, nullptr, nullptr);
    if (!window) { fprintf(stderr, "Pencere olusturulamadi!\n"); glfwTerminate(); return -1; }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // V-Sync
    glfwSetCursorPosCallback(window, cursor_callback);
    glfwSetKeyCallback(window, key_callback);

    // 2B ortografik projeksiyon (y asagi -> ekran/fare koordinatlariyla uyumlu)
    glViewport(0, 0, WIDTH, HEIGHT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, WIDTH, HEIGHT, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);

    init_scene("default");
    init_particles();

    printf("====================================================\n");
    printf(" 2D Raycasting & Dynamic Shadow Simulation (C++/OpenGL)\n");
    printf(" Suslemeler Aktif: Partikuller, LERP Gecis, Vignette\n");
    printf("====================================================\n");

    double prev = now_seconds();
    double fps = 0.0, calc_ms = 0.0;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        double start = now_seconds();
        render_frame(fps, calc_ms);
        calc_ms = (now_seconds() - start) * 1000.0;

        double cur = now_seconds();
        double dt = cur - prev;
        prev = cur;
        if (dt > 0) fps = 0.9 * fps + 0.1 * (1.0 / dt);

        glfwSwapBuffers(window);
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
