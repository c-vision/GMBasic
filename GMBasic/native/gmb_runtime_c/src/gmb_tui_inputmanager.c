/* ============================================================================
 * gmb_tui_inputmanager.c — Manager.cs (specchio ClipperLib/Inputs).
 * ============================================================================ */
#include "gmb_tui_inputmanager.h"
#include "gmb_input_field.h"   /* P7 blocco 9: regole pure dei campi (INPUT a campi) */
#include <stdio.h>
#include <string.h>

void gmb_input_field_init(gmb_input_field_t* f)
{
    memset(f, 0, sizeof(*f));
    memset(f, 0, sizeof(*f));
    f->min_len = 1;
    f->century = true;
}

void gmb_input_field_text(gmb_input_field_t* f, int x, int y, const char* value, const char* allowed,
                          int min_len, int max_len, bool clipper, gmb_input_mask_t mask, bool restore)
{
    gmb_input_field_init(f);
    f->x = x; f->y = y; f->kind = GMB_IF_TEXT;
    if (value) snprintf(f->value, sizeof(f->value), "%s", value);
    if (allowed) snprintf(f->mask, sizeof(f->mask), "%s", allowed);
    f->min_len = min_len; f->max_len = max_len; f->clipper = clipper;
    f->use_key_mask = mask; f->restore_cursor_pos = restore;
}

void gmb_input_field_masked(gmb_input_field_t* f, int x, int y, const char* value, const char* mask,
                            int min_len, int max_len, bool clipper, gmb_input_mask_t msk, bool restore)
{
    gmb_input_field_init(f);
    f->x = x; f->y = y; f->kind = GMB_IF_MASKED;
    if (value) snprintf(f->value, sizeof(f->value), "%s", value);
    if (mask) snprintf(f->mask, sizeof(f->mask), "%s", mask);
    f->min_len = min_len; f->max_len = max_len; f->clipper = clipper;
    f->use_key_mask = msk; f->restore_cursor_pos = restore;
    f->cursor_at_start = true;
}

void gmb_input_field_currency(gmb_input_field_t* f, int x, int y, double value, int decimals,
                              double min_value, double max_value, bool clipper, gmb_input_mask_t mask,
                              bool restore)
{
    gmb_input_field_init(f);
    f->x = x; f->y = y; f->kind = GMB_IF_CURRENCY;
    f->num_value = value; f->decimals = decimals;
    f->min_value = min_value; f->max_value = max_value; f->clipper = clipper;
    f->use_key_mask = mask; f->restore_cursor_pos = restore;
    f->cursor_at_start = true;
}

void gmb_input_field_date(gmb_input_field_t* f, int x, int y, const char* date, bool century,
                          bool clipper, gmb_input_mask_t mask, bool restore)
{
    gmb_input_field_init(f);
    f->x = x; f->y = y; f->kind = GMB_IF_DATE;
    if (date) snprintf(f->value, sizeof(f->value), "%s", date);
    f->century = century; f->clipper = clipper;
    f->use_key_mask = mask; f->restore_cursor_pos = restore;
    f->cursor_at_start = true;
}

void gmb_input_manager_init(gmb_input_manager_t* m)
{
    memset(m, 0, sizeof(*m));
    memset(m, 0, sizeof(*m));
    m->colors_fg = GMB_CELLCOLOR_GREEN;
    m->colors_bg = GMB_CELLCOLOR_BLACK;
    m->colors_exit_fg = GMB_CELLCOLOR_GREEN;
    m->colors_exit_bg = GMB_CELLCOLOR_BLACK;
}

void gmb_input_manager_add(gmb_input_manager_t* m, const gmb_input_field_t* f)
{
    if (m->field_count >= 16 || !f) return;
    m->fields[m->field_count++] = *f;
}

gmb_input_mask_t gmb_input_manager_mask_default(void) { return gmb_inputmask_default(); }

/* ============================================================================
 * P7 blocco 9 — INPUT a campi: le REGOLE dei quattro campi (contratto in
 * include/gmb_input_field.h). Pure e deterministiche: nessuna UI, nessun
 * display, nessun tasto. Le usano il loop @GET/READ (convalida del testo
 * confermato) e le letture FIELD.TEXT/MASK/MONEY/DATE del linguaggio, quindi
 * le quattro gambe eseguono lo stesso codice (§0bis).
 * ========================================================================== */
static char g_if_out[512];
static char g_if_err[160];

static int if_is_digit(int c) { return c >= '0' && c <= '9'; }
static int if_is_alpha(int c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }

const char* gmb_input_rules_error(void) { return g_if_err; }

/* Riporta il motivo del rifiuto e rende la stringa vuota (mai un esito muto). */
static const char* if_reject(const char* why)
{
    snprintf(g_if_err, sizeof(g_if_err), "%s", why ? why : "campo non valido");
    return "";
}

const char* gmb_input_rules_text(const char* text, const char* allowed, int minlen, int maxlen)
{
    const char* t = text ? text : "";
    int n = 0;
    g_if_err[0] = 0;
    for (const char* p = t; *p; p++)
    {
        if (allowed && *allowed && !strchr(allowed, *p)) continue;   /* filtro dei caratteri non ammessi */
        if (n + 1 >= (int)sizeof(g_if_out))
        {
            snprintf(g_if_err, sizeof(g_if_err), "testo piu' lungo del massimo consentito (%d)",
                     maxlen > 0 ? maxlen : (int)sizeof(g_if_out) - 1);
            return "";
        }
        g_if_out[n++] = *p;
    }
    g_if_out[n] = 0;
    if (maxlen > 0 && n > maxlen)
    {
        snprintf(g_if_err, sizeof(g_if_err), "testo di %d caratteri, massimo %d", n, maxlen);
        return "";
    }
    if (minlen > 0 && n < minlen)
    {
        snprintf(g_if_err, sizeof(g_if_err), "testo di %d caratteri, minimo %d", n, minlen);
        return "";
    }
    return g_if_out;
}

const char* gmb_input_rules_mask(const char* text, const char* mask)
{
    const char* t = text ? text : "";
    const char* m = mask ? mask : "";
    size_t n = 0;
    const char* p = t;
    g_if_err[0] = 0;
    if (!*m)
    {
        /* Maschera vuota = nessun vincolo: il testo passa com'e' (documentato). */
        snprintf(g_if_out, sizeof(g_if_out), "%s", t);
        return g_if_out;
    }
    for (const char* mp = m; *mp; mp++)
    {
        char ph = *mp;
        char c = *p;
        int placeholder = (ph == '9' || ph == '#' || ph == 'A' || ph == '!' ||
                           ph == 'a' || ph == 'X' || ph == '*');
        if (!placeholder)
        {
            if (c && c == ph) p++;            /* il letterale digitato si consuma */
            if (n + 1 < sizeof(g_if_out)) g_if_out[n++] = ph;
            continue;
        }
        if (!c) break;                        /* input finito: la maschera resta incompleta (non e' errore) */
        char out = c;
        int ok = 1;
        switch (ph)
        {
            case '9': case '#': ok = if_is_digit((unsigned char)c); break;
            case 'A': case '!': ok = if_is_alpha((unsigned char)c);
                                if (ok && c >= 'a' && c <= 'z') out = (char)(c - 32);
                                break;
            case 'a': ok = if_is_alpha((unsigned char)c);
                      if (ok && c >= 'A' && c <= 'Z') out = (char)(c + 32);
                      break;
            case 'X': ok = if_is_digit((unsigned char)c) || if_is_alpha((unsigned char)c);
                      if (ok && c >= 'a' && c <= 'z') out = (char)(c - 32);
                      break;
            case '*': ok = 1; break;
            default: break;
        }
        if (!ok)
        {
            snprintf(g_if_err, sizeof(g_if_err),
                     "carattere '%c' non valido per la posizione %d della maschera \"%s\"",
                     c, (int)n + 1, m);
            return "";
        }
        if (n + 1 < sizeof(g_if_out)) g_if_out[n++] = out;
        p++;
    }
    if (*p)
    {
        snprintf(g_if_err, sizeof(g_if_err), "troppi caratteri per la maschera \"%s\"", m);
        return "";
    }
    g_if_out[n] = 0;
    return g_if_out;
}

const char* gmb_input_rules_money(const char* text, int decimals)
{
    const char* s = text ? text : "";
    int neg = 0, nd = 0, nsep = 0;
    char digits[64];
    int sep_pos[16];
    g_if_err[0] = 0;
    if (decimals < 0) decimals = 0;
    if (decimals > 6)
    {
        snprintf(g_if_err, sizeof(g_if_err), "decimali %d fuori intervallo (0..6)", decimals);
        return "";
    }
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') s++;
    for (const char* p = s; *p; p++)
    {
        if (if_is_digit((unsigned char)*p))
        {
            if (nd + 1 >= (int)sizeof(digits))
            {
                snprintf(g_if_err, sizeof(g_if_err), "importo troppo lungo");
                return "";
            }
            digits[nd++] = *p;
        }
        else if (*p == ',' || *p == '.')
        {
            if (nsep >= (int)(sizeof(sep_pos) / sizeof(sep_pos[0])))
            {
                snprintf(g_if_err, sizeof(g_if_err), "troppi separatori nell'importo");
                return "";
            }
            sep_pos[nsep++] = nd;
        }
        else if (*p == ' ' || *p == '\t') continue;
        else
        {
            snprintf(g_if_err, sizeof(g_if_err), "carattere '%c' non valido in un importo", *p);
            return "";
        }
    }
    if (nd == 0)
    {
        snprintf(g_if_err, sizeof(g_if_err), "importo mancante");
        return "";
    }
    int dec_pos = nd;
    if (nsep > 0)
    {
        int after = nd - sep_pos[nsep - 1];
        if (decimals == 0) dec_pos = sep_pos[nsep - 1];            /* senza decimali la frazione si scarta */
        else if (after <= decimals) dec_pos = sep_pos[nsep - 1];   /* l'ultimo separatore e' decimale */
        else if (after == 3) dec_pos = nd;                         /* separatore di gruppo */
        else
        {
            snprintf(g_if_err, sizeof(g_if_err),
                     "%d cifre dopo il separatore: con %d decimali servono <= %d cifre o un gruppo di 3",
                     after, decimals, decimals);
            return "";
        }
    }
    /* I separatori di GRUPPO devono essere gruppi veri: il primo 1..3 cifre, i
     * successivi esattamente 3. Senza questo "12.34.5" diventerebbe 1234.50 in
     * silenzio (due gruppi falsi letti come uno). */
    {
        int prev = 0;
        for (int i = 0; i < nsep; i++)
        {
            if (dec_pos != nd && sep_pos[i] == dec_pos) break;      /* da qui in poi è la frazione */
            int glen = sep_pos[i] - prev;
            int first = (i == 0);
            if ((first && (glen < 1 || glen > 3)) || (!first && glen != 3))
            {
                snprintf(g_if_err, sizeof(g_if_err),
                         "gruppo di %d cifre prima del separatore in posizione %d: servono %s",
                         glen, sep_pos[i] + 1, first ? "1..3 cifre" : "3 cifre");
                return "";
            }
            prev = sep_pos[i];
        }
    }
    int iv = 0;
    while (iv < dec_pos && digits[iv] == '0') iv++;                /* niente zeri iniziali */
    if (iv >= dec_pos) iv = dec_pos;                               /* parte intera "0" (o assente) */
    int len = (int)sizeof(g_if_out) - 4;
    int w = 0;
    if (neg) g_if_out[w++] = '-';
    for (int i = iv; i < dec_pos && w < len; i++) g_if_out[w++] = digits[i];
    if (dec_pos == 0 || iv == dec_pos) g_if_out[w++] = '0';        /* ",50" -> "0.50": sempre una cifra intera */
    if (decimals > 0)
    {
        g_if_out[w++] = '.';
        for (int i = 0; i < decimals && w < len; i++)
        {
            int idx = dec_pos + i;
            g_if_out[w++] = idx < nd ? digits[idx] : '0';           /* frazione completata con zeri */
        }
    }
    g_if_out[w] = 0;
    return g_if_out;
}

static int if_days_in_month(int y, int m)
{
    static const int d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m < 1 || m > 12) return 0;
    if (m == 2)
    {
        int leap = (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
        return leap ? 29 : 28;
    }
    return d[m - 1];
}

const char* gmb_input_rules_date(const char* text, int century)
{
    const char* s = text ? text : "";
    int num[3] = { 0, 0, 0 }, nlen[3] = { 0, 0, 0 }, k = 0;
    g_if_err[0] = 0;
    while (*s == ' ' || *s == '\t') s++;
    for (const char* p = s; *p && k < 3; p++)
    {
        if (if_is_digit((unsigned char)*p))
        {
            if (nlen[k] >= 4)
            {
                snprintf(g_if_err, sizeof(g_if_err), "numero di data troppo lungo in \"%s\"", text ? text : "");
                return "";
            }
            num[k] = num[k] * 10 + (*p - '0');
            nlen[k]++;
        }
        else if (*p == '/' || *p == '-' || *p == '.' || *p == ' ')
        {
            if (nlen[k] == 0)
            {
                snprintf(g_if_err, sizeof(g_if_err), "data con un separatore in posizione inattesa: \"%s\"", text ? text : "");
                return "";
            }
            k++;
            while ((p[1] == ' ' || p[1] == '\t') && p[1]) p++;
        }
        else
        {
            snprintf(g_if_err, sizeof(g_if_err), "carattere '%c' non valido in una data", *p);
            return "";
        }
    }
    if (k != 2 || nlen[0] == 0 || nlen[1] == 0 || nlen[2] == 0)
    {
        snprintf(g_if_err, sizeof(g_if_err), "data incompleta (serve giorno, mese e anno): \"%s\"",
                 text ? text : "");
        return "";
    }
    int d, m, y, ylen;
    if (nlen[0] == 4) { y = num[0]; m = num[1]; d = num[2]; ylen = nlen[0]; }
    else { d = num[0]; m = num[1]; y = num[2]; ylen = nlen[2]; }
    if (ylen == 2)
    {
        if (century) y += (y <= 30 ? 2000 : 1900);
    }
    else if (ylen != 4)
    {
        snprintf(g_if_err, sizeof(g_if_err), "anno di %d cifre non valido (2 o 4)", ylen);
        return "";
    }
    if (m < 1 || m > 12)
    {
        snprintf(g_if_err, sizeof(g_if_err), "mese %d fuori intervallo (1..12)", m);
        return "";
    }
    int dim = if_days_in_month(y, m);
    if (d < 1 || d > dim)
    {
        snprintf(g_if_err, sizeof(g_if_err), "giorno %d non valido per il mese %d (max %d)", d, m, dim);
        return "";
    }
    if (century) snprintf(g_if_out, sizeof(g_if_out), "%02d/%02d/%04d", d, m, y);
    else snprintf(g_if_out, sizeof(g_if_out), "%02d/%02d/%02d", d, m, y % 100);
    return g_if_out;
}
