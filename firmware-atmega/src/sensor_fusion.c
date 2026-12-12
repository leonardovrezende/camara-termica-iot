#include "sensor_fusion.h"
#include "config.h"

void fusion_init(fusion_state_t *f) {
    for (uint8_t i = 0; i < 2U; i++) {
        f->bad_count[i]  = 0U;
        f->good_count[i] = 0U;
        f->failed[i]     = false;
    }
    f->div_count = 0U;
    f->diverging = false;
}

/* Atualiza o estado de um sensor e diz se a leitura atual pode entrar na conta.
 * Usa os mesmos limites e contagens da supervisão de segurança. */
static bool sensor_usable(fusion_state_t *f, uint8_t i, float t) {
    bool in_range = (t >= SAFETY_SENSOR_MIN_C) && (t <= SAFETY_SENSOR_MAX_C);
    if (!in_range) {
        f->good_count[i] = 0U;
        if (f->bad_count[i] < 255U) f->bad_count[i]++;
        if (f->bad_count[i] >= SAFETY_FAULT_SAMPLES) f->failed[i] = true;
        return false;
    }
    f->bad_count[i] = 0U;
    if (f->failed[i]) {
        if (f->good_count[i] < 255U) f->good_count[i]++;
        if (f->good_count[i] < SAFETY_RECOVER_SAMPLES) return false;
        f->failed[i]     = false;
        f->good_count[i] = 0U;
    }
    return true;
}

float fusion_update(fusion_state_t *f, float t1_c, float t2_c) {
    bool ok1 = sensor_usable(f, 0U, t1_c);
    bool ok2 = sensor_usable(f, 1U, t2_c);

    if (ok1 && ok2) {
        float diff = t1_c - t2_c;
        if (diff < 0.0f) diff = -diff;
        if (diff > FUSION_DIVERGE_C) {
            if (f->div_count < 255U) f->div_count++;
            if (f->div_count >= FUSION_DIVERGE_SAMPLES) f->diverging = true;
        } else {
            f->div_count = 0U;
            if (diff <= FUSION_DIVERGE_CLEAR_C) f->diverging = false;
        }
        if (f->diverging) {
            /* Sem saber qual está certo, segue o mais quente: o cooler trabalha mais
             * e a sobretemperatura dispara antes (lâmpada não é desligável). */
            return (t1_c > t2_c) ? t1_c : t2_c;
        }
        return 0.5f * (t1_c + t2_c);
    }

    /* Sem as duas leituras não há como comparar: o aviso passa a ser o de falha */
    f->div_count = 0U;
    f->diverging = false;
    if (ok1) return t1_c;
    if (ok2) return t2_c;
    return FUSION_INVALID_C;
}

uint8_t fusion_flags(const fusion_state_t *f) {
    uint8_t flags = 0U;
    if (f->failed[0]) flags |= FUSION_S1_FAIL;
    if (f->failed[1]) flags |= FUSION_S2_FAIL;
    if (f->diverging) flags |= FUSION_DIVERGE;
    return flags;
}
