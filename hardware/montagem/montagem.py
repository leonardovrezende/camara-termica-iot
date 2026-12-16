#!/usr/bin/env python3
"""Gera 3 guias limpos e essenciais de montagem física em 1 protoboard de 840 pontos:

    python3 hardware/montagem/montagem.py

Saídas:
  - pet-delta.svg    : PET (fonte PET) + Cooler Delta 80 mm + Servo MG996R
  - pet-foxconn.svg  : PET (fonte PET) + Cooler Foxconn 92 mm + Servo MG996R
  - lab-completo.svg : Lab (3x Keithley + Lâmpada isolada) + Delta 80 mm + Servo MG996R
"""

import html
import pathlib

W, H = 1560, 890

RED, BLACK, ORANGE, AMBER, GREEN, BLUE = "#dc2626", "#111827", "#ea580c", "#a16207", "#16a34a", "#2563eb"
PURPLE, CYAN, YELLOW = "#9333ea", "#0891b2", "#ca8a04"
PINK, INDIGO, TEAL, SLATE, BROWN = "#db2777", "#4f46e5", "#0d9488", "#475569", "#78350f"

BROWN_BLACK_YELLOW = ["#92400e", "#111827", "#eab308"]   # 100 kΩ
BROWN_BLACK_RED = ["#92400e", "#111827", "#dc2626"]      # 1 kΩ
BROWN_BLACK_BROWN = ["#92400e", "#111827", "#92400e"]    # 100 Ω
RED_RED_RED = ["#dc2626", "#dc2626", "#dc2626"]          # 2,2 kΩ
ORANGE_ORANGE_BROWN = ["#ea580c", "#ea580c", "#92400e"]  # 330 Ω

# 1 protoboard de 840 pontos (64 col. físicas: 2 sem nº + 1..60 + 2 sem nº)
BX0, BX1 = 380, 1545
STEP = 17.2
BY0, BY1 = 152, 416
RAIL_TOP = {"+": 168, "-": 184}  # Livre
RAIL_BOT = {"+": 382, "-": 398}  # Só metade direita (32..60): +5 V / GND
PB_ROW = {r: 216 + i * 13.5 for i, r in enumerate("abcde")}
PB_ROW.update({r: 299 + i * 13.5 for i, r in enumerate("fghij")})


def col_x(c):
    return 412 + (c + 1) * STEP


def h(c, r):
    return (col_x(c), PB_ROW[r])


def rb(c, s):
    return (col_x(c), RAIL_BOT[s])


def render(mode: str, cooler: str, filename: str) -> None:
    is_lab = (mode == "lab")
    is_delta = (cooler == "delta")
    out = []

    def add(s: str) -> None:
        out.append(s)

    def text(x, y, s, size=13, anchor="start", weight="normal", color="#1f2937"):
        add(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" '
            f'font-weight="{weight}" fill="{color}">{html.escape(str(s))}</text>')

    def wire(points, color, width=2.4):
        pts = " ".join(f"{x},{y}" for x, y in points)
        add(f'<polyline points="{pts}" fill="none" stroke="#ffffff" stroke-width="{width + 2.8}" '
            f'stroke-linejoin="round" stroke-linecap="round"/>')
        add(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="{width}" '
            f'stroke-linejoin="round" stroke-linecap="round"/>')
        for x, y in (points[0], points[-1]):
            add(f'<circle cx="{x}" cy="{y}" r="3.0" fill="{color}"/>')

    def resistor_h(x1, y1, x2, y2, bands, body=24):
        add(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="#6b7280" stroke-width="1.8"/>')
        mx, my = (x1 + x2) / 2, (y1 + y2) / 2
        add(f'<rect x="{mx - body / 2}" y="{my - 5}" width="{body}" height="10" rx="3.5" fill="#e8d3a8" stroke="#9a7b4f"/>')
        step = (body - 8) / 3
        for i, c in enumerate(bands):
            add(f'<rect x="{mx - body / 2 + 3.5 + i * step}" y="{my - 5}" width="3.2" height="10" fill="{c}"/>')

    def resistor_v(x, y1, y2, bands, body=22):
        add(f'<line x1="{x}" y1="{y1}" x2="{x}" y2="{y2}" stroke="#6b7280" stroke-width="1.8"/>')
        my = (y1 + y2) / 2
        add(f'<rect x="{x - 5}" y="{my - body / 2}" width="10" height="{body}" rx="3.5" fill="#e8d3a8" stroke="#9a7b4f"/>')
        step = (body - 8) / 3
        for i, c in enumerate(bands):
            add(f'<rect x="{x - 5}" y="{my - body / 2 + 3.5 + i * step}" width="10" height="3.2" fill="{c}"/>')

    cooler_title = "Cooler Delta 80 mm" if is_delta else "Cooler Foxconn 92 mm"
    env_title = "Laboratório (3× Keithley)" if is_lab else "Bancada PET"

    add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
        'font-family="DejaVu Sans, Arial, sans-serif">')
    add(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')
    text(20, 32, f"Montagem — {env_title} · {cooler_title}", 18.0, weight="bold", color="#0f172a")
    text(1540, 30, "Desligar 5 V da fonte antes de plugar USB", 10.5, "end", "bold", "#dc2626")

    # ================ COLUNA ESQUERDA: FONTE + SERVO + COOLER ================
    if not is_lab:
        add('<rect x="20" y="54" width="305" height="146" rx="8" fill="#f8fafc" stroke="#374151" stroke-width="1.8"/>')
        text(172, 72, "Fonte Multi-output PET (INDEP)", 11.0, "middle", "bold")
        for rx, bg, st, lbl, val, col in (
            (28, "#fff7ed", ORANGE, "SLAVE · Servo", "6,0 V · 2,5 A", ORANGE),
            (126, "#faf5ff", PURPLE, "MASTER · Cooler", "12,0 V · 0,8 A", PURPLE),
            (224, "#fef2f2", RED, "5V / 3A", "5,0 V fixo", RED),
        ):
            add(f'<rect x="{rx}" y="80" width="92" height="42" rx="5" fill="{bg}" stroke="{st}"/>')
            text(rx + 46, 95, lbl, 8.6, "middle", "bold", col)
            text(rx + 46, 111, val, 9.0, "middle", "bold", col)
        text(172, 136, "Unir os 3 pretos '−' · Não usar os 2 amarelos", 8.4, "middle", "bold", "#dc2626")

        P_SRV_G, P_SRV_P = 44, 100
        P_FAN_G, P_FAN_P = 142, 198
        P_5V_G, P_5V_P = 244, 292
        for x, c, s in ((P_SRV_G, BLACK, "−"), (P_SRV_P, ORANGE, "+"),
                        (P_FAN_G, BLACK, "−"), (P_FAN_P, PURPLE, "+"),
                        (P_5V_G, BLACK, "−"), (P_5V_P, RED, "+")):
            add(f'<circle cx="{x}" cy="160" r="7.5" fill="{c}"/>')
            text(x, 164.2, s, 12, "middle", "bold", "#fff")
        for gx in (72, 170):
            add(f'<circle cx="{gx}" cy="160" r="6.5" fill="#fde047" stroke="#ca8a04" stroke-width="1.4"/>')
            text(gx, 164, "×", 12, "middle", "bold", "#b91c1c")
    else:
        add('<rect x="20" y="54" width="305" height="146" rx="8" fill="#f8fafc" stroke="#374151" stroke-width="1.8"/>')
        text(172, 72, "Keithley 1 (2231A-30-3)", 11.0, "middle", "bold")
        for rx, bg, st, lbl, val, col in (
            (28, "#faf5ff", PURPLE, "CH1 · Cooler", "12,0 V · 0,8 A", PURPLE),
            (126, "#fff7ed", ORANGE, "CH2 · Servo", "6,0 V · 2,5 A", ORANGE),
            (224, "#fef2f2", RED, "CH3 · Lógica", "5,0 V · 1,2 A", RED),
        ):
            add(f'<rect x="{rx}" y="80" width="92" height="42" rx="5" fill="{bg}" stroke="{st}"/>')
            text(rx + 46, 95, lbl, 8.6, "middle", "bold", col)
            text(rx + 46, 111, val, 9.0, "middle", "bold", col)
        text(172, 136, "Unir CH1 '−' ↔ CH2 '−' ↔ CH3 '−' na fonte", 8.4, "middle", "bold", "#111827")

        P_FAN_P, P_FAN_G = 52, 96
        P_SRV_P, P_SRV_G = 150, 194
        P_5V_P, P_5V_G = 248, 292
        for x, c, s in ((P_FAN_P, PURPLE, "+"), (P_FAN_G, BLACK, "−"),
                        (P_SRV_P, ORANGE, "+"), (P_SRV_G, BLACK, "−"),
                        (P_5V_P, RED, "+"), (P_5V_G, BLACK, "−")):
            add(f'<circle cx="{x}" cy="160" r="7.5" fill="{c}"/>')
            text(x, 164.2, s, 12, "middle", "bold", "#fff")

    # Estrela de GND nos 3 bornes '−'
    gnd_min, gnd_max = min(P_SRV_G, P_FAN_G, P_5V_G), max(P_SRV_G, P_FAN_G, P_5V_G)
    for gx in (P_SRV_G, P_FAN_G, P_5V_G):
        wire([(gx, 168), (gx, 210)], BLACK, 2.5)
    wire([(gnd_min, 210), (gnd_max, 210)], BLACK, 2.8)
    for gx in (P_SRV_G, P_FAN_G, P_5V_G):
        add(f'<circle cx="{gx}" cy="210" r="3.8" fill="{BLACK}"/>')

    # ---------------- SERVO MG996R ----------------
    add('<rect x="20" y="238" width="305" height="118" rx="8" fill="#fff7ed" stroke="#ea580c" stroke-width="1.8"/>')
    add('<rect x="34" y="264" width="44" height="62" rx="4" fill="#1f2937" stroke="#0f172a" stroke-width="1.5"/>')
    add('<rect x="40" y="294" width="32" height="18" rx="2" fill="#be185d"/>')
    text(56, 306, "MG996R", 6.5, "middle", "bold", "#fff")
    add('<rect x="22" y="274" width="68" height="10" rx="5" fill="#374151" stroke="#111827"/>')
    add('<circle cx="56" cy="279" r="5.5" fill="#6b7280" stroke="#111827"/>')
    text(104, 266, "Servo MG996R (Tampa)", 11.2, "start", "bold", "#9a3412")
    text(104, 288, "Vermelho: +6 V direto", 9.0, "start", color="#334155")
    text(104, 306, "Marrom: GND direto", 9.0, "start", color="#334155")
    text(104, 324, "Laranja: PWM → 330 Ω → D11", 9.0, "start", color="#334155")
    wire([(P_SRV_P, 168), (P_SRV_P, 238)], ORANGE, 2.6)
    wire([(P_SRV_G, 210), (P_SRV_G, 238)], BROWN, 2.4)

    # ---------------- COOLER ----------------
    add('<rect x="20" y="380" width="305" height="162" rx="8" fill="#f8fafc" stroke="#7c3aed" stroke-width="1.8"/>')
    FX, FY = 80, 461
    add(f'<rect x="{FX - 42}" y="{FY - 42}" width="84" height="84" rx="8" fill="#e5e7eb" stroke="#374151" stroke-width="1.6"/>')
    add(f'<circle cx="{FX}" cy="{FY}" r="33" fill="#d1d5db" stroke="#374151"/>')
    for a_ in (0, 51, 103, 154, 206, 257, 309):
        add(f'<ellipse cx="{FX}" cy="{FY - 16}" rx="5.5" ry="13.5" fill="#6b7280" transform="rotate({a_} {FX} {FY})"/>')
    add(f'<circle cx="{FX}" cy="{FY}" r="9" fill="#374151"/>')
    if is_delta:
        text(138, 405, "Delta QUR0812SH (80 mm)", 10.6, "start", "bold", "#5b21b6")
        cooler_lines = [
            ("1 amarelo", "tac. → 1 kΩ → D9", YELLOW),
            ("2 vermelho", "+12 V direto", RED),
            ("3 preto", "GND direto", BLACK),
            ("4 azul", "PWM → 2×100 Ω → D10", BLUE),
            ("5 vazio", "—", "#94a3b8"),
        ]
        for i, (pin_t, dst_t, col_t) in enumerate(cooler_lines):
            text(138, 428 + i * 20, f"{pin_t}:", 8.7, "start", "bold", col_t)
            text(198, 428 + i * 20, dst_t, 8.7, "start", color="#334155")
        tach_color = YELLOW
    else:
        text(138, 405, "Foxconn PVA092G12H (92 mm)", 10.2, "start", "bold", "#5b21b6")
        cooler_lines = [
            ("1 preto", "GND direto", BLACK),
            ("2 amarelo", "+12 V direto", AMBER),
            ("3 verde", "tac. → 1 kΩ → D9", GREEN),
            ("4 azul", "PWM → 2×100 Ω → D10", BLUE),
        ]
        for i, (pin_t, dst_t, col_t) in enumerate(cooler_lines):
            text(138, 434 + i * 22, f"{pin_t}:", 8.8, "start", "bold", col_t)
            text(198, 434 + i * 22, dst_t, 8.8, "start", color="#334155")
        tach_color = GREEN

    wire([(P_FAN_P, 168), (P_FAN_P, 220), (336, 220), (336, 368), (198, 368), (198, 380)], PURPLE, 2.6)
    wire([(P_FAN_G, 210), (344, 210), (344, 374), (142, 374), (142, 380)], BLACK, 2.4)

    # ================ PROTOBOARD 840 PONTOS ================
    add(f'<rect x="{BX0}" y="{BY0}" width="{BX1 - BX0}" height="{BY1 - BY0}" rx="8" fill="#f8fafc" stroke="#94a3b8" stroke-width="1.8"/>')

    def draw_rail(y, sign, color, label_w=True, mute_left=False, mute_right=False):
        x_l_beg, x_l_end = col_x(1) - 2, col_x(29) + 6
        x_r_beg, x_r_end = col_x(32) - 2, col_x(60) + 6
        add(f'<line x1="{x_l_beg}" y1="{y - 5.5}" x2="{x_l_end}" y2="{y - 5.5}" stroke="{"#94a3b8" if mute_left else color}" stroke-width="1.2" opacity="{"0.2" if mute_left else "0.8"}"/>')
        add(f'<line x1="{x_r_beg}" y1="{y - 5.5}" x2="{x_r_end}" y2="{y - 5.5}" stroke="{"#94a3b8" if mute_right else color}" stroke-width="1.4" opacity="{"0.2" if mute_right else "0.85"}"/>')
        for start in (1, 7, 13, 19, 25):
            for k in range(5):
                add(f'<rect x="{col_x(start + k) - 1.7}" y="{y - 1.8}" width="3.5" height="3.5" fill="{"#e2e8f0" if mute_left else "#9ca3af"}"/>')
        for start in (32, 38, 44, 50, 56):
            for k in range(5):
                add(f'<rect x="{col_x(start + k) - 1.7}" y="{y - 1.8}" width="3.5" height="3.5" fill="{"#e2e8f0" if mute_right else "#64748b"}"/>')
        text(BX0 + 10, y + 4, "+" if sign == "+" else "−", 12, "middle", "bold", "#cbd5e1" if (mute_left and mute_right) else color)
        if label_w:
            text((x_l_end + x_r_beg) / 2, y + 3, "W", 8.5, "middle", "bold", "#cbd5e1")

    draw_rail(RAIL_TOP["+"], "+", "#94a3b8", False, mute_left=True, mute_right=True)
    draw_rail(RAIL_TOP["-"], "-", "#94a3b8", True, mute_left=True, mute_right=True)
    draw_rail(RAIL_BOT["+"], "+", RED, False, mute_left=True, mute_right=False)
    draw_rail(RAIL_BOT["-"], "-", BLUE, True, mute_left=True, mute_right=False)

    for c in range(-1, 63):
        for r, y in PB_ROW.items():
            add(f'<rect x="{col_x(c) - 1.7}" y="{y - 1.7}" width="3.4" height="3.4" fill="#cbd5e1"/>')
        if c in (1, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60):
            text(col_x(c), 204, str(c), 8.5, "middle", color="#64748b")
    for r, y in PB_ROW.items():
        text(BX0 + 11, y + 3, r, 9, "middle", color="#64748b")
    add(f'<rect x="{BX0 + 22}" y="283" width="{BX1 - BX0 - 34}" height="6" fill="#e2e8f0"/>')
    text(col_x(46), RAIL_BOT["+"] - 10, "+5 V / GND (col. 32..60)", 8.3, "start", "bold", RED)

    # ---------------- RESISTORES ESQUERDA: COOLER + SERVO ----------------
    C_TACH_FAN, C_TACH_UNO = 6, 9
    C_PWM_FAN, C_PWM_MID, C_PWM_UNO = 13, 16, 19
    C_SRV_IN, C_SRV_UNO = 23, 26

    resistor_h(*h(C_TACH_FAN, "f"), *h(C_TACH_UNO, "f"), BROWN_BLACK_RED)
    text(col_x(7.5), PB_ROW["g"] + 6, "1 kΩ", 8.5, "middle", "bold")

    resistor_h(*h(C_PWM_FAN, "h"), *h(C_PWM_MID, "h"), BROWN_BLACK_BROWN)
    resistor_h(*h(C_PWM_MID, "i"), *h(C_PWM_UNO, "i"), BROWN_BLACK_BROWN)
    text(col_x(16), PB_ROW["g"] - 2, "2×100 Ω", 8.5, "middle", "bold")

    resistor_h(*h(C_SRV_IN, "g"), *h(C_SRV_UNO, "g"), ORANGE_ORANGE_BROWN)
    text(col_x(24.5), PB_ROW["h"] + 6, "330 Ω", 8.5, "middle", "bold", ORANGE)

    wire([(325, 322), (350, 322), (350, 286), (col_x(C_SRV_IN), 286), h(C_SRV_IN, "f")], ORANGE, 2.3)
    wire([(325, 458), (354, 458), (354, 366), (col_x(C_TACH_FAN), 366), h(C_TACH_FAN, "j")], tach_color, 2.2)
    wire([(325, 478), (362, 478), (362, 358), (col_x(C_PWM_FAN), 358), h(C_PWM_FAN, "j")], BLUE, 2.2)

    # ---------------- DIREITA: LM35 + UART 1k/2,2k + ESP32 ----------------
    C_LM_VS, C_LM_VO, C_LM_GND = 33, 34, 36
    lx = col_x(34.5)
    add(f'<path d="M{lx - 26} 124 h52 v-10 a26 24 0 0 0 -52 0 z" fill="#1f2937"/>')
    text(lx, 116, "LM35", 9.8, "middle", "bold", "#fff")
    for x_p, color, lbl in ((col_x(C_LM_VS), RED, "+Vs"), (col_x(C_LM_VO) + 2, ORANGE, "Vout"), (col_x(C_LM_GND), BLACK, "GND")):
        add(f'<line x1="{x_p}" y1="124" x2="{x_p}" y2="135" stroke="#9ca3af" stroke-width="2.2"/>')
        text(x_p, 145, lbl, 7.6, "middle", "bold", color)
    wire([(col_x(C_LM_VS), 148), rb(C_LM_VS, "+")], RED, 2.0)
    wire([(col_x(C_LM_VO), 148), h(C_LM_VO, "f")], ORANGE, 2.0)
    wire([(col_x(C_LM_GND), 148), h(C_LM_GND, "f")], BLACK, 2.0)

    resistor_h(*h(C_LM_VO, "h"), *h(C_LM_GND, "h"), BROWN_BLACK_YELLOW, body=20)
    text(col_x(C_LM_VS) - 5, PB_ROW["h"] + 3, "100 kΩ", 8.0, "end", "bold")
    x_cap, y_cap1, y_cap2 = col_x(C_LM_GND), PB_ROW["j"], RAIL_BOT["+"]
    add(f'<line x1="{x_cap}" y1="{y_cap1}" x2="{x_cap}" y2="{y_cap2}" stroke="#6b7280" stroke-width="1.8"/>')
    add(f'<ellipse cx="{x_cap}" cy="{(y_cap1 + y_cap2) / 2}" rx="5.5" ry="6.5" fill="#f59e0b" stroke="#92400e"/>')
    text(col_x(C_LM_VS) - 5, (y_cap1 + y_cap2) / 2 + 3, "100 nF", 8.0, "end", "bold", "#92400e")

    C_D1, C_NODE = 37, 39
    resistor_h(*h(C_D1, "g"), *h(C_NODE, "g"), BROWN_BLACK_RED, body=20)
    text(col_x(38), PB_ROW["f"] - 4, "1 kΩ", 8.3, "middle", "bold")
    resistor_v(col_x(C_NODE), PB_ROW["i"], RAIL_BOT["-"], RED_RED_RED)
    text(col_x(C_NODE) + 7, (PB_ROW["i"] + RAIL_BOT["-"]) / 2 + 2, "2,2 kΩ", 8.1, "start", "bold", RED)

    # ESP32 NodeMCU ESP-32S em col. 41..59 (GND=54, 5V=59)
    ESP_C0 = 41
    ESP_TOP_PINS = ["GND", "P23", "P22", "TX", "RX", "P21", "GND", "P19", "P18", "P5",
                    "P17", "P16", "P4", "P0", "P2", "P15", "SD1", "SD0", "CLK"]
    ESP_BOT_PINS = ["3V3", "EN", "SVP", "SVN", "P34", "P35", "P32", "P33", "P25", "P26",
                    "P27", "P14", "P12", "GND", "P13", "SD2", "SD3", "CMD", "5V"]
    ex0, ex1 = col_x(ESP_C0) - 8, col_x(ESP_C0 + 18) + 8
    ey0, ey1 = PB_ROW["b"] - 4, PB_ROW["i"] + 4
    add(f'<rect x="{ex0}" y="{ey0}" width="{ex1 - ex0}" height="{ey1 - ey0}" rx="7" fill="#1e293b" stroke="#0f172a" stroke-width="2"/>')
    add(f'<rect x="{ex0 + 28}" y="{ey0 + 16}" width="88" height="62" rx="4" fill="#94a3b8" stroke="#64748b"/>')
    text(ex0 + 72, ey0 + 44, "ESP32", 10.5, "middle", "bold", "#0f172a")
    text(ex0 + 72, ey0 + 58, "col. 41..59", 8.2, "middle", color="#1e293b")
    add(f'<rect x="{ex1 - 6}" y="{(ey0 + ey1) / 2 - 13}" width="18" height="26" rx="3" fill="#cbd5e1" stroke="#475569"/>')
    text(ex1 + 3, (ey0 + ey1) / 2 + 2.5, "USB", 7, "middle", "bold", "#0f172a")

    ESP_COL_GND_B, ESP_COL_5V = ESP_C0 + 13, ESP_C0 + 18
    ESP_COL_P17, ESP_COL_P16 = ESP_C0 + 10, ESP_C0 + 11
    for i in range(19):
        c = ESP_C0 + i
        x = col_x(c)
        top_n, bot_n = ESP_TOP_PINS[i], ESP_BOT_PINS[i]
        tc = BLUE if top_n == "P17" else (GREEN if top_n == "P16" else "#94a3b8")
        bc = RED if bot_n == "5V" else (BLACK if i == 13 else "#94a3b8")
        add(f'<circle cx="{x}" cy="{PB_ROW["b"]}" r="2.5" fill="{tc}" stroke="#fff" stroke-width="0.6"/>')
        add(f'<circle cx="{x}" cy="{PB_ROW["i"]}" r="2.5" fill="{bc}" stroke="#fff" stroke-width="0.6"/>')
        if top_n in ("P17", "P16"):
            text(x, PB_ROW["b"] + 10, top_n, 7.5, "middle", "bold", "#fff")
        if bot_n == "5V":
            text(x, PB_ROW["i"] - 6, "5V", 7.8, "middle", "bold", "#fca5a5")
        if i == 13:
            text(x, PB_ROW["i"] - 6, "GND", 7.5, "middle", "bold", "#e2e8f0")

    wire([h(ESP_COL_5V, "j"), rb(ESP_COL_5V, "+")], RED, 2.3)
    wire([h(ESP_COL_GND_B, "j"), rb(ESP_COL_GND_B, "-")], BLACK, 2.3)
    wire([h(C_NODE, "f"), (col_x(C_NODE), 124), (col_x(ESP_COL_P16), 124), h(ESP_COL_P16, "a")], GREEN, 2.2)
    text(col_x(45.5), 119, "3,3 V → P16", 8.5, "middle", "bold", GREEN)

    # +5 V / GND da fonte entrando no trilho inferior direito (col. 32)
    wire([(P_5V_P, 168), (P_5V_P, 218), (368, 218), (368, 430), (col_x(32), 430), rb(32, "+")], RED, 2.6)
    wire([(P_5V_G, 210), (374, 210), (374, 440), (col_x(32) + 8, 440), (col_x(32) + 8, RAIL_BOT["-"]), rb(32, "-")], BLACK, 2.6)

    # ================ PAINEL FRONTAL (LCD I2C + Encoder) ================
    add('<rect x="20" y="576" width="435" height="218" rx="10" fill="#f8fafc" stroke="#334155" stroke-width="1.6" stroke-dasharray="6 4"/>')
    text(238, 598, "Painel Frontal (jumpers M-F)", 10.8, "middle", "bold", "#0f172a")
    add('<rect x="38" y="612" width="260" height="114" rx="6" fill="#166534" stroke="#14532d" stroke-width="1.8"/>')
    add('<rect x="52" y="632" width="232" height="62" rx="3" fill="#1e3a8a" stroke="#0f172a" stroke-width="1.5"/>')
    add('<rect x="60" y="638" width="216" height="50" rx="2" fill="#1d4ed8"/>')
    text(70, 660, "T:35.0C SP:36.0", 13.5, "start", "bold", "#e0f2fe")
    text(70, 681, "E:-1.0  F: 0%  ", 13.5, "start", "bold", "#e0f2fe")
    text(168, 716, "LCD 1602A + I2C", 9.0, "middle", "bold", "#dcfce7")
    text(168, 748, "VCC/GND → +5V/− (col. 32..60)", 8.8, "middle", color="#334155")
    text(168, 765, "SDA → A4 · SCL → A5", 8.8, "middle", "bold", PINK)

    EX, EY = 376, 668
    add(f'<rect x="{EX - 42}" y="{EY - 44}" width="84" height="88" rx="8" fill="#e2e8f0" stroke="#334155" stroke-width="1.6"/>')
    add(f'<circle cx="{EX}" cy="{EY - 6}" r="22" fill="#475569" stroke="#0f172a" stroke-width="1.8"/>')
    add(f'<circle cx="{EX}" cy="{EY - 6}" r="13" fill="#94a3b8"/>')
    add(f'<line x1="{EX}" y1="{EY - 19}" x2="{EX}" y2="{EY - 8}" stroke="#0f172a" stroke-width="2.4"/>')
    text(EX, EY + 32, "Encoder", 9.8, "middle", "bold", "#0f172a")
    text(EX, EY + 66, "CLK D2 · DT D3", 8.4, "middle", color="#334155")
    text(EX, EY + 81, "SW D4 · GND −", 8.4, "middle", color="#334155")

    # ================ ARDUINO UNO ================
    UX0, UY0, UX1, UY1 = 560, 574, 1160, 728
    add(f'<rect x="{UX0}" y="{UY0}" width="{UX1 - UX0}" height="{UY1 - UY0}" rx="10" fill="#0f766e" stroke="#134e4a" stroke-width="2"/>')
    text((UX0 + UX1) / 2, 656, "Arduino Uno (ATmega328P)", 15.5, "middle", "bold", "#fff")

    DIG_PINS = [("D13", ""), ("D12", ""), ("D11", "Servo"), ("D10", "PWM"),
                ("D9", "tac."), ("D8", ""), ("D7", ""), ("D6", ""),
                ("D5", ""), ("D4", "SW"), ("D3", "DT"), ("D2", "CLK"),
                ("D1", "TX"), ("D0", "RX")]
    UNO = {}
    for i, (name, sub) in enumerate(DIG_PINS):
        px = UX0 + 26 + i * 42
        UNO[name] = (px, UY0)
        used = bool(sub)
        add(f'<rect x="{px - 5.5}" y="{UY0 - 5.5}" width="11" height="11" fill="{"#111827" if used else "#115e59"}"/>')
        text(px, UY0 + 20, name, 9.5, "middle", "bold", "#fff" if used else "#5eead4")
        if used:
            text(px, UY0 + 32, sub, 8.0, "middle", color="#ccfbf1")

    BOT_PINS = [("5V", "+5V", 610, "#fff"), ("GND", "comum", 660, "#ccfbf1"),
                ("GND2", "LM35", 712, "#fde68a"), ("A0", "LM35", 792, "#fed7aa"),
                ("A1", "Porta", 848, "#ccfbf1"), ("A2", "", 904, ""),
                ("A3", "", 974, ""), ("A4", "SDA", 1034, "#f9a8d4"),
                ("A5", "SCL", 1094, "#c4b5fd")]
    for name, sub, px, scol in BOT_PINS:
        UNO[name] = (px, UY1)
        used = bool(sub)
        add(f'<rect x="{px - 5.5}" y="{UY1 - 5.5}" width="11" height="11" fill="{"#111827" if used else "#115e59"}"/>')
        lbl = "GND" if name == "GND2" else name
        text(px, UY1 - 12, lbl, 9.5, "middle", "bold", "#fff" if used else "#5eead4")
        if used:
            text(px, UY1 - 24, sub, 7.8, "middle", color=scol)

    # Fios do Uno -> protoboard
    wire([rb(35, "+"), (col_x(35), 452), (542, 452), (542, 750), (UNO["5V"][0], 750), UNO["5V"]], RED, 2.2)
    wire([rb(35, "-"), (col_x(35) + 6, 462), (532, 462), (532, 762), (UNO["GND"][0], 762), UNO["GND"]], BLACK, 2.2)
    wire([h(C_LM_GND, "i"), (col_x(C_LM_GND), 474), (520, 474), (520, 776), (UNO["GND2"][0], 776), UNO["GND2"]], BLACK, 2.2)
    wire([h(C_LM_VO, "j"), (col_x(C_LM_VO), 486), (510, 486), (510, 790), (UNO["A0"][0], 790), UNO["A0"]], ORANGE, 2.1)

    wire([h(C_TACH_UNO, "j"), (col_x(C_TACH_UNO), 516), (UNO["D9"][0], 516), UNO["D9"]], GREEN, 2.2)
    wire([h(C_PWM_UNO, "j"), (col_x(C_PWM_UNO), 504), (UNO["D10"][0], 504), UNO["D10"]], CYAN, 2.2)
    wire([h(C_SRV_UNO, "j"), (col_x(C_SRV_UNO), 492), (UNO["D11"][0], 492), UNO["D11"]], ORANGE, 2.2)
    wire([h(C_D1, "i"), (col_x(C_D1), 528), (UNO["D1"][0], 528), UNO["D1"]], GREEN, 2.2)
    wire([h(ESP_COL_P17, "a"), (col_x(ESP_COL_P17), 106), (1536, 106), (1536, 466), (1180, 466), (1180, 540), (UNO["D0"][0], 540), UNO["D0"]], BLUE, 2.2)
    text(col_x(55), 100, "P17 → D0", 8.5, "middle", "bold", BLUE)

    # LCD I2C e Encoder -> Painel Frontal
    wire([UNO["A4"], (UNO["A4"][0], 810), (484, 810), (484, 660), (455, 660)], PINK, 2.2)
    wire([UNO["A5"], (UNO["A5"][0], 822), (474, 822), (474, 674), (455, 674)], INDIGO, 2.2)
    wire([UNO["D2"], (UNO["D2"][0], 550), (486, 550), (486, 632), (455, 632)], SLATE, 2.1)
    text(585, 545, "Encoder (D2, D3, D4)", 8.3, "start", "bold", SLATE)

    # ================ FIM DE CURSO (+ LÂMPADA NO LAB) ================
    SX, SY = 1385, 512
    add(f'<rect x="{SX - 125}" y="{SY - 26}" width="250" height="54" rx="8" fill="#fef9c3" stroke="#a16207" stroke-width="1.6"/>')
    text(SX, SY - 6, "Fim de curso KW4-3Z-3", 10.0, "middle", "bold", "#713f12")
    text(SX, SY + 12, "COM → GND (−) · NC → A1", 9.0, "middle", color="#854d0e")
    wire([UNO["A1"], (UNO["A1"][0], 838), (1222, 838), (1222, SY), (SX - 125, SY)], TEAL, 2.2)
    wire([(SX + 125, SY), (1522, SY), (1522, RAIL_BOT["-"]), rb(58, "-")], BLACK, 2.0)

    if is_lab:
        add('<rect x="1250" y="574" width="290" height="236" rx="8" fill="#fffbeb" stroke="#b45309" stroke-width="1.8"/>')
        text(1395, 594, "Keithley 2 + 3 · Lâmpada 60 W", 10.4, "middle", "bold", "#92400e")
        text(1395, 610, "4× 0–30 V em série (isolada, sem GND comum)", 8.6, "middle", color="#78350f")
        text(1264, 640, "K2", 9.5, "start", "bold", "#92400e")
        for x, c, s in ((1298, RED, "+"), (1352, BLACK, "−"), (1436, RED, "+"), (1490, BLACK, "−")):
            add(f'<circle cx="{x}" cy="636" r="7" fill="{c}"/>')
            text(x, 639.8, s, 11.5, "middle", "bold", "#fff")
        wire([(1352, 643), (1352, 655), (1436, 655), (1436, 643)], YELLOW, 2.2)
        text(1264, 690, "K3", 9.5, "start", "bold", "#92400e")
        for x, c, s in ((1298, RED, "+"), (1352, BLACK, "−"), (1436, RED, "+"), (1490, BLACK, "−")):
            add(f'<circle cx="{x}" cy="686" r="7" fill="{c}"/>')
            text(x, 689.8, s, 11.5, "middle", "bold", "#fff")
        wire([(1352, 693), (1352, 705), (1436, 705), (1436, 693)], YELLOW, 2.2)
        wire([(1490, 643), (1490, 667), (1298, 667), (1298, 679)], YELLOW, 2.2)
        add('<circle cx="1395" cy="756" r="22" fill="#fef3c7" stroke="#b45309" stroke-width="2"/>')
        add('<path d="M1383 756 q6 -12 12 0 q6 12 12 0" fill="none" stroke="#b45309" stroke-width="2"/>')
        wire([(1298, 643), (1276, 643), (1276, 756), (1373, 756)], RED, 2.2)
        wire([(1490, 693), (1490, 756), (1417, 756)], BLACK, 2.2)
        text(1395, 794, "Halógena 60 W", 9.4, "middle", "bold", "#92400e")

    add("</svg>")
    dest = pathlib.Path(__file__).with_name(filename)
    dest.write_text("\n".join(out), encoding="utf-8")
    print(f"Gerado {dest}")


if __name__ == "__main__":
    render("pet", "delta", "pet-delta.svg")
    render("pet", "foxconn", "pet-foxconn.svg")
    render("lab", "delta", "lab-completo.svg")
