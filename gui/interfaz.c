#define _WIN32_WINNT 0x0600
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <wchar.h>
#include "../memoria.h"
#include "../RoundRobin.h"
#include "../generador.h"
#include "../simulacion.h"
#include "../buddy.h"
#include "../config.h"

#define BLANCO      RGB(255,255,255)
#define NEGRO       RGB(44,44,42)
#define GRIS        RGB(95,94,90)
#define BORDE       RGB(209,207,200)
#define FLECHA      RGB(136,135,128)
#define SOBRA       RGB(241,239,232)
#define AZUL        RGB(55,138,221)
#define AZUL_FONDO  RGB(230,241,251)
#define AZUL_BORDE  RGB(24,95,165)
#define AZUL_TEXTO  RGB(12,68,124)

COLORREF fondos[4]  = { RGB(238,237,254), RGB(250,238,218), RGB(225,245,238), RGB(250,236,231) };
COLORREF medios[4]  = { RGB(83,74,183),   RGB(133,79,11),   RGB(15,110,86),   RGB(153,60,29) };
COLORREF oscuros[4] = { RGB(60,52,137),   RGB(99,56,6),     RGB(8,80,65),     RGB(113,43,19) };

#define ANCHO_VENTANA 684
#define ANCHO_UTIL    594
#define IZQ           45
#define ANCHO_MIN     81
#define POR_FILA      7

Config config;
ControlSim ctrl;
Memoria *memoria = NULL;
ColaRR cola;
Proceso listo;
int siguiente_id = 1;
int corriendo = 0;
int hay_listo = 0;
int ver_estadisticas = 0;

int at_id = 0, at_tam = 0, at_antes = 0, at_despues = 0;

int atendidos = 0;
int suma_tiempos = 0;
double suma_ocupacion = 0;

int posicion_velocidad = 55;
int arrastrando = 0;
int scroll_y = 0;
float escala = 1;

HWND campo_cuanto, campo_tam, campo_cuanto_max;
HFONT f_chica, f_normal, f_media, f_grande, f_campo;
HBRUSH brocha_blanca;

int colocar(Proceso p) {
    if (config.algoritmo == BUDDY) {
        return buddy_colocar(memoria, p);
    }
    return peor_ajuste(memoria, p);
}

void reiniciar(void) {
    liberar_memoria(memoria);
    memoria = crear_memoria(config.tam_memoria);
    iniciar_cola(&cola);
    siguiente_id = 1;
    hay_listo = 0;
    ver_estadisticas = 0;
    at_id = 0;
    atendidos = 0;
    suma_tiempos = 0;
    suma_ocupacion = 0;
    inicializar_control(&ctrl, config.velocidad_ms);
}

void paso(void) {
    Bloque *b;
    int usado = 0;

    avanzar_ciclo(&ctrl);

    if (cola.n < MAX_COLA) {
        listo.llegada = ctrl.ciclo_actual;
        if (colocar(listo)) {
            encolar(&cola, buscar_bloque(memoria, listo.id));
            listo = generar_proceso(siguiente_id++, config.tam_max_proceso, config.cuanto_max_proceso);
        }
    }

    at_id = 0;
    b = desencolar(&cola);
    if (b != NULL) {
        at_id = b->proc.id;
        at_tam = b->proc.tam;
        at_antes = b->proc.cuanto;

        b->proc.cuanto -= config.cuanto_sistema;
        if (b->proc.cuanto < 0) {
            b->proc.cuanto = 0;
        }
        at_despues = b->proc.cuanto;

        if (b->proc.cuanto > 0) {
            encolar(&cola, b);
        } else {
            atendidos++;
            suma_tiempos += ctrl.ciclo_actual - b->proc.llegada + 1;
            if (config.algoritmo == BUDDY) {
                buddy_liberar(memoria, at_id);
                buddy_fusionar(memoria);
            } else {
                liberar_proceso(memoria, at_id);
                condensar_huecos(memoria);
            }
        }
    }

    for (b = memoria->cabeza; b != NULL; b = b->sig) {
        if (b->proc.id != 0) {
            usado += b->proc.tam;
        }
    }
    suma_ocupacion += usado * 100.0 / memoria->tam_total;
}

void caja(HDC hdc, int x, int y, int an, int al, int radio, COLORREF fondo, COLORREF borde, int grosor) {
    HBRUSH brocha = CreateSolidBrush(fondo);
    HPEN pluma = CreatePen(PS_SOLID, grosor, borde);
    HGDIOBJ b_ant = SelectObject(hdc, brocha);
    HGDIOBJ p_ant = SelectObject(hdc, pluma);

    RoundRect(hdc, x, y, x + an, y + al, radio * 2, radio * 2);

    SelectObject(hdc, b_ant);
    SelectObject(hdc, p_ant);
    DeleteObject(brocha);
    DeleteObject(pluma);
}

void caja_punteada(HDC hdc, int x, int y, int an, int al) {
    DWORD patron[2] = { 5, 4 };
    LOGBRUSH lb = { BS_SOLID, BORDE, 0 };
    HPEN pluma = ExtCreatePen(PS_COSMETIC | PS_USERSTYLE, 1, &lb, 2, patron);
    HGDIOBJ p_ant = SelectObject(hdc, pluma);
    HGDIOBJ b_ant = SelectObject(hdc, GetStockObject(NULL_BRUSH));

    Rectangle(hdc, x, y, x + an, y + al);

    SelectObject(hdc, p_ant);
    SelectObject(hdc, b_ant);
    DeleteObject(pluma);
}

void linea(HDC hdc, int x1, int y1, int x2, int y2, int grosor, COLORREF color) {
    HPEN pluma = CreatePen(PS_SOLID, grosor, color);
    HGDIOBJ p_ant = SelectObject(hdc, pluma);

    MoveToEx(hdc, x1, y1, NULL);
    LineTo(hdc, x2, y2);

    SelectObject(hdc, p_ant);
    DeleteObject(pluma);
}

void texto(HDC hdc, int x, int y, const wchar_t *s, HFONT fuente, COLORREF color, UINT alinear) {
    RECT r;

    r.top = y - 20;
    r.bottom = y + 20;
    if (alinear == DT_LEFT) {
        r.left = x;
        r.right = x + 600;
    } else if (alinear == DT_RIGHT) {
        r.left = x - 600;
        r.right = x;
    } else {
        r.left = x - 300;
        r.right = x + 300;
    }
    SelectObject(hdc, fuente);
    SetTextColor(hdc, color);
    DrawTextW(hdc, s, -1, &r, alinear | DT_VCENTER | DT_SINGLELINE);
}

void texto_lista(HDC hdc, int x, const wchar_t *s) {
    SIZE medida;
    POINT t[3];
    HBRUSH brocha = CreateSolidBrush(NEGRO);
    HGDIOBJ b_ant, p_ant;

    texto(hdc, x, 123, s, f_normal, NEGRO, DT_LEFT);
    GetTextExtentPoint32W(hdc, s, (int)wcslen(s), &medida);
    t[0].x = x + medida.cx + 5;
    t[0].y = 120;
    t[1].x = t[0].x + 8;
    t[1].y = 120;
    t[2].x = t[0].x + 4;
    t[2].y = 126;

    b_ant = SelectObject(hdc, brocha);
    p_ant = SelectObject(hdc, GetStockObject(NULL_PEN));
    Polygon(hdc, t, 3);
    SelectObject(hdc, b_ant);
    SelectObject(hdc, p_ant);
    DeleteObject(brocha);
}

void dibujar_encabezado(HDC hdc) {
    wchar_t s[40];
    int perilla = 295 + posicion_velocidad;
    HBRUSH brocha;
    HPEN pluma;
    HGDIOBJ b_ant, p_ant;

    texto(hdc, 33, 41, L"Simulador de memoria", f_media, NEGRO, DT_LEFT);
    texto(hdc, 224, 41, L"Velocidad", f_chica, GRIS, DT_LEFT);

    linea(hdc, 295, 41, 395, 41, 2, BORDE);
    linea(hdc, 295, 41, perilla, 41, 2, AZUL);
    brocha = CreateSolidBrush(AZUL_FONDO);
    pluma = CreatePen(PS_SOLID, 1, AZUL_BORDE);
    b_ant = SelectObject(hdc, brocha);
    p_ant = SelectObject(hdc, pluma);
    Ellipse(hdc, perilla - 7, 34, perilla + 8, 49);
    SelectObject(hdc, b_ant);
    SelectObject(hdc, p_ant);
    DeleteObject(brocha);
    DeleteObject(pluma);

    caja(hdc, 414, 26, 73, 30, 4, AZUL_FONDO, AZUL_BORDE, 1);
    texto(hdc, 450, 41, L"Iniciar", f_media, AZUL_TEXTO, DT_CENTER);
    caja(hdc, 492, 26, 73, 30, 4, BLANCO, BORDE, 1);
    texto(hdc, 528, 41, L"Detener", f_normal, NEGRO, DT_CENTER);

    caja(hdc, 571, 26, 81, 30, 15, BLANCO, BORDE, 1);
    wsprintfW(s, L"Ciclo %d", ctrl.ciclo_actual);
    texto(hdc, 611, 41, s, f_normal, NEGRO, DT_CENTER);
}

void dibujar_parametros(HDC hdc) {
    const wchar_t *nombres[5] = { L"Memoria (KB)", L"Algoritmo", L"Cuanto sistema", L"Tamaño máx.", L"Cuanto máx." };
    wchar_t s[40];
    int i, x;

    caja(hdc, 33, 74, 619, 86, 8, BLANCO, BORDE, 1);
    for (i = 0; i < 5; i++) {
        x = IZQ + i * 120;
        texto(hdc, x, 93, nombres[i], f_chica, GRIS, DT_LEFT);
        caja(hdc, x, 105, 112, 36, 4, BLANCO, BORDE, 1);
    }

    wsprintfW(s, L"%d", config.tam_memoria);
    texto_lista(hdc, IZQ + 10, s);
    if (config.algoritmo == BUDDY) {
        texto_lista(hdc, IZQ + 130, L"Buddy");
    } else {
        texto_lista(hdc, IZQ + 130, L"Peor ajuste");
    }
}

int tam_de(Bloque *b) {
    if (config.algoritmo == BUDDY) {
        return b->tam_bloque;
    }
    return b->proc.tam;
}

void calcular_anchos(Bloque **lista, int n, int *anchos) {
    int fijo[POR_FILA] = { 0 };
    int i, cambio, libre;
    double total;

    if (n > POR_FILA) {
        for (i = 0; i < n; i++) {
            anchos[i] = ANCHO_UTIL / POR_FILA;
            if (i % POR_FILA == POR_FILA - 1) {
                anchos[i] += ANCHO_UTIL % POR_FILA;
            }
        }
        return;
    }

    do {
        cambio = 0;
        libre = ANCHO_UTIL;
        total = 0;
        for (i = 0; i < n; i++) {
            if (fijo[i]) {
                libre -= ANCHO_MIN;
            } else {
                total += sqrt(tam_de(lista[i]));
            }
        }
        for (i = 0; i < n; i++) {
            if (fijo[i]) {
                anchos[i] = ANCHO_MIN;
            } else {
                anchos[i] = (int)(libre * sqrt(tam_de(lista[i])) / total);
                if (anchos[i] < ANCHO_MIN) {
                    fijo[i] = 1;
                    cambio = 1;
                }
            }
        }
    } while (cambio);

    total = 0;
    for (i = 0; i < n; i++) {
        total += anchos[i];
    }
    anchos[n - 1] += ANCHO_UTIL - (int)total;
}

int contar_bloques(void) {
    Bloque *b;
    int n = 0;

    for (b = memoria->cabeza; b != NULL; b = b->sig) {
        n++;
    }
    return n;
}

int altura_memoria(void) {
    int filas = (contar_bloques() + POR_FILA - 1) / POR_FILA;

    if (config.algoritmo == BUDDY) {
        return 181 + (filas - 1) * 134;
    }
    return 149 + (filas - 1) * 102;
}

int altura_cola(void) {
    int filas = (cola.n + POR_FILA - 1) / POR_FILA;

    if (filas < 1) {
        filas = 1;
    }
    return 173 + (filas - 1) * 77;
}

int altura_total(void) {
    int alto = 171 + altura_memoria() + 11 + altura_cola() + 12;

    if (ver_estadisticas) {
        alto += 180;
    }
    return alto + 12;
}

int dibujar_memoria(HDC hdc, int arriba) {
    static Bloque *lista[600];
    static int anchos[600];
    Bloque *b;
    wchar_t s[40];
    int buddy = (config.algoritmo == BUDDY);
    int n = 0, paso_fila, altura, i, x, y, cx, c, tam, fin;

    for (b = memoria->cabeza; b != NULL && n < 600; b = b->sig) {
        lista[n++] = b;
    }
    calcular_anchos(lista, n, anchos);

    paso_fila = buddy ? 134 : 102;
    altura = altura_memoria();

    caja(hdc, 33, arriba, 619, altura, 8, BLANCO, BORDE, 1);
    texto(hdc, IZQ, arriba + 20, L"Memoria", f_media, NEGRO, DT_LEFT);

    x = IZQ;
    for (i = 0; i < n; i++) {
        b = lista[i];
        if (i % POR_FILA == 0) {
            x = IZQ;
        }
        y = arriba + (buddy ? 54 : 34) + (i / POR_FILA) * paso_fila;
        cx = x + anchos[i] / 2;
        tam = b->proc.tam;

        if (buddy) {
            wsprintfW(s, L"bloque %d", b->tam_bloque);
            texto(hdc, cx, y - 11, s, f_chica, GRIS, DT_CENTER);
        }

        if (b->proc.id == 0) {
            caja_punteada(hdc, x + 1, y, anchos[i], buddy ? 89 : 70);
            texto(hdc, cx, y + 26, L"Libre", f_media, NEGRO, DT_CENTER);
            wsprintfW(s, L"%d KB", tam);
            texto(hdc, cx, y + 45, s, f_chica, GRIS, DT_CENTER);
        } else {
            c = (b->proc.id - 1) % 4;
            caja(hdc, x, y, anchos[i] + 1, 70, 0, fondos[c], medios[c], 1);
            wsprintfW(s, L"P%d", b->proc.id);
            texto(hdc, cx, y + 19, s, f_media, oscuros[c], DT_CENTER);
            wsprintfW(s, L"%d KB", tam);
            texto(hdc, cx, y + 38, s, f_chica, medios[c], DT_CENTER);
            wsprintfW(s, L"cuanto %d", b->proc.cuanto);
            texto(hdc, cx, y + 54, s, f_chica, medios[c], DT_CENTER);
            if (buddy) {
                caja(hdc, x, y + 69, anchos[i] + 1, 20, 0, SOBRA, FLECHA, 1);
                wsprintfW(s, L"sobra %d KB", b->tam_bloque - tam);
                texto(hdc, cx, y + 79, s, f_chica, NEGRO, DT_CENTER);
            }
        }

        y += buddy ? 105 : 92;
        wsprintfW(s, L"%d", b->inicio);
        texto(hdc, x, y, s, f_chica, GRIS, DT_LEFT);
        x += anchos[i];
        if (i == n - 1) {
            fin = b->inicio + tam_de(b);
            if (buddy || anchos[i] < 100) {
                wsprintfW(s, L"%d", fin);
            } else {
                wsprintfW(s, L"%d KB", fin);
            }
            texto(hdc, x, y, s, f_chica, GRIS, DT_RIGHT);
        }
    }
    return altura;
}

int dibujar_cola(HDC hdc, int arriba) {
    wchar_t s[100];
    int n = cola.n;
    int k = n < POR_FILA ? n : POR_FILA;
    int ancho = 155, hueco = 37;
    int filas, i, x, y, c, abajo;
    int altura = altura_cola();
    Bloque *b;

    if (n > 3) {
        hueco = 22;
        ancho = (ANCHO_UTIL - (k - 1) * hueco) / k;
        if (ancho > 155) {
            ancho = 155;
        }
    }
    filas = n == 0 ? 1 : (n + POR_FILA - 1) / POR_FILA;

    caja(hdc, 33, arriba, 619, altura, 8, BLANCO, BORDE, 1);
    texto(hdc, IZQ, arriba + 20, L"Cola Round Robin", f_media, NEGRO, DT_LEFT);

    for (i = 0; i < n; i++) {
        b = cola.fila[i];
        x = IZQ + (i % POR_FILA) * (ancho + hueco);
        y = arriba + 35 + (i / POR_FILA) * 77;
        c = (b->proc.id - 1) % 4;

        caja(hdc, x, y, ancho, 69, 8, fondos[c], medios[c], i == 0 ? 2 : 1);
        wsprintfW(s, L"P%d", b->proc.id);
        texto(hdc, x + ancho / 2, y + 18, s, f_media, oscuros[c], DT_CENTER);
        wsprintfW(s, L"%d KB", b->proc.tam);
        texto(hdc, x + ancho / 2, y + 37, s, f_chica, medios[c], DT_CENTER);
        wsprintfW(s, L"cuanto %d", b->proc.cuanto);
        texto(hdc, x + ancho / 2, y + 53, s, f_chica, medios[c], DT_CENTER);

        if (i < n - 1 && i % POR_FILA != POR_FILA - 1) {
            int fin = x + ancho + hueco - 4;
            linea(hdc, x + ancho + 4, y + 34, fin, y + 34, 1, FLECHA);
            linea(hdc, fin - 6, y + 29, fin, y + 34, 1, FLECHA);
            linea(hdc, fin - 6, y + 39, fin, y + 34, 1, FLECHA);
        }
    }

    abajo = arriba + 128 + (filas - 1) * 77;
    if (at_id != 0) {
        wsprintfW(s, L"Atendiendo: P%d · %d KB · cuanto %d → %d", at_id, at_tam, at_antes, at_despues);
    } else {
        wsprintfW(s, L"Atendiendo: ninguno");
    }
    texto(hdc, IZQ, abajo, s, f_normal, NEGRO, DT_LEFT);

    if (hay_listo) {
        wsprintfW(s, L"Esperando hueco: P%d · %d KB · cuanto %d", listo.id, listo.tam, listo.cuanto);
    } else {
        wsprintfW(s, L"Esperando hueco: ninguno");
    }
    texto(hdc, IZQ, abajo + 22, s, f_normal, NEGRO, DT_LEFT);

    return altura;
}

void dibujar_estadisticas(HDC hdc, int arriba) {
    const wchar_t *titulos[3] = { L"Procesos atendidos", L"Tiempo medio de atención", L"Ocupación de memoria" };
    const wchar_t *unidades[3] = { L"en total", L"ciclos por proceso", L"promedio de la simulación" };
    wchar_t valores[3][20];
    wchar_t s[60];
    double medio = 0, ocupacion = 0;
    int i, x;

    if (atendidos > 0) {
        medio = (double)suma_tiempos / atendidos;
    }
    if (ctrl.ciclo_actual > 0) {
        ocupacion = suma_ocupacion / ctrl.ciclo_actual;
    }
    _snwprintf(valores[0], 20, L"%d", atendidos);
    _snwprintf(valores[1], 20, L"%.1f", medio);
    _snwprintf(valores[2], 20, L"%.0f %%", ocupacion);

    caja(hdc, 33, arriba, 619, 168, 8, BLANCO, BORDE, 1);
    texto(hdc, IZQ, arriba + 24, L"Estadísticas", f_media, NEGRO, DT_LEFT);
    caja(hdc, 412, arriba + 9, 228, 30, 15, BLANCO, BORDE, 1);
    wsprintfW(s, L"Simulación detenida · ciclo %d", ctrl.ciclo_actual);
    texto(hdc, 526, arriba + 24, s, f_chica, GRIS, DT_CENTER);

    for (i = 0; i < 3; i++) {
        x = IZQ + i * 202;
        caja(hdc, x, arriba + 50, 190, 106, 8, BLANCO, BORDE, 1);
        texto(hdc, x + 15, arriba + 72, titulos[i], f_chica, GRIS, DT_LEFT);
        texto(hdc, x + 15, arriba + 105, valores[i], f_grande, NEGRO, DT_LEFT);
        texto(hdc, x + 15, arriba + 136, unidades[i], f_chica, GRIS, DT_LEFT);
    }
}

void dibujar_todo(HDC hdc) {
    int y = 171;

    SetBkMode(hdc, TRANSPARENT);
    caja(hdc, 12, 12, 660, altura_total() - 24, 8, BLANCO, BORDE, 1);

    dibujar_encabezado(hdc);
    dibujar_parametros(hdc);
    y += dibujar_memoria(hdc, y) + 11;
    y += dibujar_cola(hdc, y) + 12;
    if (ver_estadisticas) {
        dibujar_estadisticas(hdc, y);
    }
}

int escalar(int v) {
    return (int)(v * escala);
}

void acomodar_campos(void) {
    MoveWindow(campo_cuanto, escalar(IZQ + 250), escalar(114 - scroll_y), escalar(92), escalar(19), TRUE);
    MoveWindow(campo_tam, escalar(IZQ + 370), escalar(114 - scroll_y), escalar(92), escalar(19), TRUE);
    MoveWindow(campo_cuanto_max, escalar(IZQ + 490), escalar(114 - scroll_y), escalar(92), escalar(19), TRUE);
}

void ajustar_ventana(HWND hwnd, int encoger) {
    int alto = altura_total();
    DWORD estilo = GetWindowLong(hwnd, GWL_STYLE);
    RECT area, actual, r, cliente;
    SCROLLINFO si;
    int ancho_v, alto_v, y;

    if (IsIconic(hwnd)) {
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    SystemParametersInfo(SPI_GETWORKAREA, 0, &area, 0);
    GetWindowRect(hwnd, &actual);

    r.left = 0;
    r.top = 0;
    r.right = escalar(ANCHO_VENTANA);
    r.bottom = escalar(alto);
    AdjustWindowRect(&r, estilo & ~WS_VSCROLL, FALSE);
    ancho_v = r.right - r.left;
    alto_v = r.bottom - r.top;

    if (alto_v > area.bottom - area.top) {
        alto_v = area.bottom - area.top;
        ancho_v += GetSystemMetrics(SM_CXVSCROLL);
    }
    if (!encoger && alto_v < actual.bottom - actual.top) {
        alto_v = actual.bottom - actual.top;
        ancho_v = actual.right - actual.left;
    }
    if (alto_v != actual.bottom - actual.top || ancho_v != actual.right - actual.left) {
        y = actual.top;
        if (y + alto_v > area.bottom) {
            y = area.bottom - alto_v;
        }
        SetWindowPos(hwnd, NULL, actual.left, y, ancho_v, alto_v, SWP_NOZORDER);
    }

    GetClientRect(hwnd, &cliente);
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = alto - 1;
    si.nPage = (int)(cliente.bottom / escala) + 1;
    if (scroll_y > alto - (int)si.nPage) {
        scroll_y = alto - (int)si.nPage;
    }
    if (scroll_y < 0) {
        scroll_y = 0;
    }
    si.nPos = scroll_y;
    SetScrollInfo(hwnd, SB_VERT, &si, TRUE);

    acomodar_campos();
    InvalidateRect(hwnd, NULL, FALSE);
}

void mover_scroll(HWND hwnd, int nuevo) {
    SCROLLINFO si;
    int maximo;

    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE;
    GetScrollInfo(hwnd, SB_VERT, &si);
    maximo = si.nMax - (int)si.nPage + 1;

    if (nuevo > maximo) {
        nuevo = maximo;
    }
    if (nuevo < 0) {
        nuevo = 0;
    }
    scroll_y = nuevo;
    SetScrollPos(hwnd, SB_VERT, scroll_y, TRUE);
    acomodar_campos();
    InvalidateRect(hwnd, NULL, FALSE);
}

void pintar(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    HDC mem = CreateCompatibleDC(hdc);
    RECT r;
    HBITMAP bmp;
    XFORM t;

    GetClientRect(hwnd, &r);
    bmp = CreateCompatibleBitmap(hdc, r.right, r.bottom);
    SelectObject(mem, bmp);
    FillRect(mem, &r, brocha_blanca);

    SetGraphicsMode(mem, GM_ADVANCED);
    t.eM11 = escala;
    t.eM12 = 0;
    t.eM21 = 0;
    t.eM22 = escala;
    t.eDx = 0;
    t.eDy = -scroll_y * escala;
    SetWorldTransform(mem, &t);
    dibujar_todo(mem);
    ModifyWorldTransform(mem, NULL, MWT_IDENTITY);

    BitBlt(hdc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
    DeleteDC(mem);
    DeleteObject(bmp);
    EndPaint(hwnd, &ps);
}

void bloquear_campos(int bloquear) {
    SendMessage(campo_cuanto, EM_SETREADONLY, bloquear, 0);
    SendMessage(campo_tam, EM_SETREADONLY, bloquear, 0);
    SendMessage(campo_cuanto_max, EM_SETREADONLY, bloquear, 0);
}

int leer_campo(HWND campo) {
    wchar_t s[16];

    GetWindowTextW(campo, s, 16);
    return (int)wcstol(s, NULL, 10);
}

void iniciar(HWND hwnd) {
    config.cuanto_sistema = leer_campo(campo_cuanto);
    config.tam_max_proceso = leer_campo(campo_tam);
    config.cuanto_max_proceso = leer_campo(campo_cuanto_max);

    if (config.cuanto_sistema < 1 || config.cuanto_max_proceso < 1) {
        MessageBoxW(hwnd, L"Los cuantos deben ser mayores a 0", L"Error", MB_ICONWARNING);
        return;
    }
    if (config.tam_max_proceso < SPLIT_MIN || config.tam_max_proceso > config.tam_memoria) {
        MessageBoxW(hwnd, L"El tamaño máximo debe estar entre 32 KB y el tamaño de la memoria", L"Error", MB_ICONWARNING);
        return;
    }

    reiniciar();
    listo = generar_proceso(siguiente_id++, config.tam_max_proceso, config.cuanto_max_proceso);
    hay_listo = 1;
    corriendo = 1;
    bloquear_campos(TRUE);
    scroll_y = 0;
    ajustar_ventana(hwnd, 1);
    SetTimer(hwnd, 1, config.velocidad_ms, NULL);
}

void detener(HWND hwnd) {
    KillTimer(hwnd, 1);
    solicitar_paro(&ctrl);
    corriendo = 0;
    ver_estadisticas = 1;
    bloquear_campos(FALSE);
    ajustar_ventana(hwnd, 0);
    mover_scroll(hwnd, 100000);
}

int menu_opciones(HWND hwnd, int x, const wchar_t **opciones, int n) {
    HMENU menu = CreatePopupMenu();
    POINT p;
    int i, sel;

    for (i = 0; i < n; i++) {
        AppendMenuW(menu, MF_STRING, i + 1, opciones[i]);
    }
    p.x = escalar(x);
    p.y = escalar(141 - scroll_y);
    ClientToScreen(hwnd, &p);
    sel = TrackPopupMenu(menu, TPM_RETURNCMD, p.x, p.y, 0, hwnd, NULL);
    DestroyMenu(menu);
    return sel;
}

void mover_velocidad(HWND hwnd, int x) {
    posicion_velocidad = x - 295;
    if (posicion_velocidad < 0) {
        posicion_velocidad = 0;
    }
    if (posicion_velocidad > 100) {
        posicion_velocidad = 100;
    }
    config.velocidad_ms = 2000 - posicion_velocidad * 19;
    ctrl.velocidad_ms = config.velocidad_ms;
    InvalidateRect(hwnd, NULL, FALSE);
}

void clic(HWND hwnd, int x, int y) {
    const wchar_t *memorias[3] = { L"1024", L"4096", L"8192" };
    const wchar_t *algoritmos[2] = { L"Peor ajuste", L"Buddy system" };
    int tams[3] = { 1024, 4096, 8192 };
    int sel;

    SetFocus(hwnd);

    if (x >= 287 && x <= 403 && y >= 31 && y <= 51) {
        arrastrando = 1;
        SetCapture(hwnd);
        mover_velocidad(hwnd, x);
    } else if (x >= 414 && x <= 487 && y >= 26 && y <= 56) {
        if (!corriendo) {
            iniciar(hwnd);
        }
    } else if (x >= 492 && x <= 565 && y >= 26 && y <= 56) {
        if (corriendo) {
            detener(hwnd);
        }
    } else if (!corriendo && y >= 105 && y <= 141) {
        if (x >= IZQ && x <= IZQ + 112) {
            sel = menu_opciones(hwnd, IZQ, memorias, 3);
            if (sel > 0) {
                config.tam_memoria = tams[sel - 1];
                reiniciar();
                ajustar_ventana(hwnd, 1);
            }
        } else if (x >= IZQ + 120 && x <= IZQ + 232) {
            sel = menu_opciones(hwnd, IZQ + 120, algoritmos, 2);
            if (sel > 0) {
                config.algoritmo = sel == 1 ? PEOR_AJUSTE : BUDDY;
                reiniciar();
                ajustar_ventana(hwnd, 1);
            }
        }
    }
}

HWND crear_campo(HWND hwnd, const wchar_t *valor) {
    HWND campo = CreateWindowW(L"EDIT", valor, WS_CHILD | WS_VISIBLE | ES_NUMBER | ES_AUTOHSCROLL,
                               0, 0, 0, 0, hwnd, NULL, GetModuleHandle(NULL), NULL);

    SendMessage(campo, WM_SETFONT, (WPARAM)f_campo, TRUE);
    SendMessage(campo, EM_SETLIMITTEXT, 4, 0);
    SendMessage(campo, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    return campo;
}

HFONT crear_fuente(int tam, int peso, const wchar_t *nombre) {
    return CreateFontW(-tam, 0, 0, 0, peso, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, nombre);
}

void crear_fuentes(void) {
    const wchar_t *normal = L"Segoe UI";
    const wchar_t *media = L"Segoe UI";

    if (AddFontResourceExW(L"fuentes\\Inter-Regular.otf", FR_PRIVATE, 0) > 0 &&
        AddFontResourceExW(L"fuentes\\Inter-Medium.otf", FR_PRIVATE, 0) > 0) {
        normal = L"Inter";
        media = L"Inter Medium";
    }
    f_chica = crear_fuente(12, FW_NORMAL, normal);
    f_normal = crear_fuente(14, FW_NORMAL, normal);
    f_media = crear_fuente(14, FW_MEDIUM, media);
    f_grande = crear_fuente(29, FW_MEDIUM, media);
    f_campo = crear_fuente(escalar(14), FW_NORMAL, normal);
}

LRESULT CALLBACK procedimiento(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            campo_cuanto = crear_campo(hwnd, L"2");
            campo_tam = crear_campo(hwnd, L"3000");
            campo_cuanto_max = crear_campo(hwnd, L"5");
            return 0;

        case WM_TIMER:
            paso();
            ajustar_ventana(hwnd, 0);
            return 0;

        case WM_LBUTTONDOWN:
            clic(hwnd, (int)(GET_X_LPARAM(lp) / escala), (int)(GET_Y_LPARAM(lp) / escala) + scroll_y);
            return 0;

        case WM_MOUSEMOVE:
            if (arrastrando) {
                mover_velocidad(hwnd, (int)(GET_X_LPARAM(lp) / escala));
            }
            return 0;

        case WM_LBUTTONUP:
            if (arrastrando) {
                arrastrando = 0;
                ReleaseCapture();
                if (corriendo) {
                    SetTimer(hwnd, 1, config.velocidad_ms, NULL);
                }
            }
            return 0;

        case WM_MOUSEWHEEL:
            mover_scroll(hwnd, scroll_y - GET_WHEEL_DELTA_WPARAM(wp) / 3);
            return 0;

        case WM_VSCROLL:
            if (LOWORD(wp) == SB_LINEUP) {
                mover_scroll(hwnd, scroll_y - 30);
            } else if (LOWORD(wp) == SB_LINEDOWN) {
                mover_scroll(hwnd, scroll_y + 30);
            } else if (LOWORD(wp) == SB_PAGEUP) {
                mover_scroll(hwnd, scroll_y - 200);
            } else if (LOWORD(wp) == SB_PAGEDOWN) {
                mover_scroll(hwnd, scroll_y + 200);
            } else if (LOWORD(wp) == SB_THUMBTRACK) {
                mover_scroll(hwnd, HIWORD(wp));
            }
            return 0;

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC:
            SetTextColor((HDC)wp, NEGRO);
            SetBkColor((HDC)wp, BLANCO);
            return (LRESULT)brocha_blanca;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            pintar(hwnd);
            return 0;

        case WM_DESTROY:
            liberar_memoria(memoria);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR args, int mostrar) {
    WNDCLASSW clase = { 0 };
    HWND hwnd;
    HDC pantalla;
    MSG msg;

    GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDPIAware")();
    pantalla = GetDC(NULL);
    escala = GetDeviceCaps(pantalla, LOGPIXELSX) / 96.0f;
    ReleaseDC(NULL, pantalla);

    srand((unsigned int)time(NULL));
    config.tam_memoria = 4096;
    config.algoritmo = PEOR_AJUSTE;
    config.velocidad_ms = 2000 - posicion_velocidad * 19;

    brocha_blanca = CreateSolidBrush(BLANCO);
    crear_fuentes();
    reiniciar();

    clase.lpfnWndProc = procedimiento;
    clase.hInstance = inst;
    clase.hCursor = LoadCursor(NULL, IDC_ARROW);
    clase.lpszClassName = L"SimuladorMemoria";
    RegisterClassW(&clase);

    hwnd = CreateWindowW(L"SimuladorMemoria", L"Simulador de memoria",
                         WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VSCROLL | WS_CLIPCHILDREN,
                         CW_USEDEFAULT, CW_USEDEFAULT, escalar(ANCHO_VENTANA), escalar(520), NULL, NULL, inst, NULL);
    ajustar_ventana(hwnd, 1);
    ShowWindow(hwnd, mostrar);
    UpdateWindow(hwnd);

    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
