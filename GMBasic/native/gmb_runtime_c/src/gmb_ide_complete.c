/* ============================================================================
 * gmb_ide_complete.c — IntelliSense minimale (vedi include/gmb_ide_complete.h).
 *
 * Le parole chiave/tipi/funzioni/costanti vengono da `gmb_ide_syntax.c` (la stessa
 * lista dell'evidenziazione), gli eventi dei controlli da `gmb_ide_events.c`: qui
 * c'è solo l'assemblaggio dei candidati, il contesto al cursore e i membri VB6.
 * ============================================================================ */
#include "gmb_ide_complete.h"

#include "gmb_ide_events.h"
#include "gmb_ide_syntax.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* ---- accumulator ---------------------------------------------------------- */

#define MAX_ENTRIES 512
#define ENTRY_LEN   64

static char g_entries[MAX_ENTRIES][ENTRY_LEN];
static int g_nentries;

static void entries_reset(void) { g_nentries = 0; }

/* 1 se la parola è già presente (case-insensitive). */
static int entry_index(const char* w)
{
    for (int i = 0; i < g_nentries; i++)
        if (!strcasecmp(g_entries[i], w)) return i;
    return -1;
}

static void entry_add(const char* w)
{
    if (!w || !*w || g_nentries >= MAX_ENTRIES) return;
    if (entry_index(w) >= 0) return;
    snprintf(g_entries[g_nentries], ENTRY_LEN, "%s", w);
    g_nentries++;
}

static int cmp_entry(const void* a, const void* b)
{
    return strcasecmp((const char*)a, (const char*)b);
}

static int has_prefix_ci(const char* w, const char* prefix)
{
    if (!prefix || !*prefix) return 1;
    return strncasecmp(w, prefix, strlen(prefix)) == 0;
}

/* Scrive le voci che iniziano con `prefix`, ordinate e separate da ';'. */
static int emit(const char* prefix, char* out, int cap)
{
    int w = 0;
    if (!out || cap <= 0) return 0;
    out[0] = '\0';
    if (g_nentries == 0) return 0;
    qsort(g_entries, (size_t)g_nentries, ENTRY_LEN, cmp_entry);
    for (int i = 0; i < g_nentries; i++) {
        const char* w2 = g_entries[i];
        int n;
        if (!has_prefix_ci(w2, prefix)) continue;
        n = (int)strlen(w2);
        if (w + n + 2 >= cap) break;
        if (w) out[w++] = ';';
        memcpy(out + w, w2, (size_t)n);
        w += n;
        out[w] = '\0';
    }
    return w;
}

/* ---- catalogo dei controlli (fornito dall'host) --------------------------- */

#define MAX_CONTROLS 128

typedef struct {
    char name[ENTRY_LEN];
    char type[ENTRY_LEN];
} control_t;

static control_t g_controls[MAX_CONTROLS];
static int g_ncontrols;

static void copy_trimmed(char* dst, int cap, const char* begin, const char* end)
{
    int n = 0;
    while (begin < end && (*begin == ' ' || *begin == '\t')) begin++;
    while (end > begin && (end[-1] == ' ' || end[-1] == '\t')) end--;
    while (begin < end && n < cap - 1) dst[n++] = *begin++;
    dst[n] = '\0';
}

int gmb_ide_complete_controls(const char* spec)
{
    g_ncontrols = 0;
    if (!spec) return 0;
    const char* p = spec;
    while (*p && g_ncontrols < MAX_CONTROLS) {
        const char* end = strchr(p, ';');
        if (!end) end = p + strlen(p);
        const char* colon = memchr(p, ':', (size_t)(end - p));
        if (colon) {
            copy_trimmed(g_controls[g_ncontrols].name, ENTRY_LEN, p, colon);
            copy_trimmed(g_controls[g_ncontrols].type, ENTRY_LEN, colon + 1, end);
            if (g_controls[g_ncontrols].name[0]) g_ncontrols++;
        } else {
            copy_trimmed(g_controls[g_ncontrols].name, ENTRY_LEN, p, end);
            g_controls[g_ncontrols].type[0] = '\0';
            if (g_controls[g_ncontrols].name[0]) g_ncontrols++;
        }
        p = *end ? end + 1 : end;
    }
    return g_ncontrols;
}

int gmb_ide_complete_control_count(void) { return g_ncontrols; }

const char* gmb_ide_complete_control_at(int i)
{
    if (i < 0 || i >= g_ncontrols) return NULL;
    return g_controls[i].name;
}

static const char* control_type(const char* name)
{
    for (int i = 0; i < g_ncontrols; i++)
        if (!strcasecmp(g_controls[i].name, name)) return g_controls[i].type;
    return NULL;
}

/* ---- identificatori dichiarati nel testo ---------------------------------- */

static int is_decl_keyword(const char* w)
{
    static const char* const k[] = {
        "dim", "private", "public", "global", "static", "sub", "function",
        "property", "const", "type", "enum", "class", "friend", "get", "let", "set", NULL
    };
    for (int i = 0; k[i]; i++) if (!strcasecmp(w, k[i])) return 1;
    return 0;
}

/* Raccoglie gli identificatori dichiarati: Dim/Private/Public/Global/Static X,
 * Sub/Function/Property [Get|Let|Set] X, Const X, Type/Enum/Class X. */
static void scan_declarations(const char* text)
{
    const char* p = text;
    int want = 0;                 /* la prossima parola è un identificatore */
    while (p && *p) {
        if (*p == '\'') {                          /* commento: a fine riga */
            while (*p && *p != '\n') p++;
            want = 0;
            continue;
        }
        if (*p == '"') {                           /* stringa: "" = escape */
            p++;
            while (*p) {
                if (*p == '"') {
                    if (p[1] == '"') { p += 2; continue; }
                    p++;
                    break;
                }
                p++;
            }
            continue;
        }
        if (isalpha((unsigned char)*p) || *p == '_') {
            char word[ENTRY_LEN];
            int n = 0;
            while (isalnum((unsigned char)*p) || *p == '_') {
                if (n < ENTRY_LEN - 1) word[n++] = *p;
                p++;
            }
            word[n] = '\0';
            if (want) {
                /* "Private Sub Foo": il primo nome dopo la coppia è Foo. */
                if (is_decl_keyword(word)) continue;
                entry_add(word);
                want = 0;
            } else if (is_decl_keyword(word)) {
                want = 1;
            }
            continue;
        }
        if (*p == '\n') want = 0;
        p++;
    }
}

/* ---- candidati ------------------------------------------------------------ */

int gmb_ide_complete_candidates(const char* text, const char* prefix, char* out, int cap)
{
    static const int k_classes[] = {
        GMB_IDE_SYN_KEYWORD, GMB_IDE_SYN_TYPE,
        GMB_IDE_SYN_FUNCTION, GMB_IDE_SYN_CONSTANT
    };

    if (!out || cap <= 0) return -1;
    entries_reset();

    for (size_t c = 0; c < sizeof(k_classes) / sizeof(k_classes[0]); c++) {
        int cls = k_classes[c];
        int n = gmb_ide_syntax_word_count(cls);
        for (int i = 0; i < n; i++) {
            const char* w = gmb_ide_syntax_word_at(cls, i);
            if (w) entry_add(w);
        }
    }

    if (text) scan_declarations(text);

    for (int i = 0; i < g_ncontrols; i++) {
        entry_add(g_controls[i].name);
        int n = gmb_ide_event_count(g_controls[i].type);
        for (int e = 0; e < n; e++) {
            const char* ev = gmb_ide_event_at(g_controls[i].type, e);
            char handler[2 * ENTRY_LEN];
            if (!ev) continue;
            snprintf(handler, sizeof(handler), "%s_%s", g_controls[i].name, ev);
            entry_add(handler);
        }
    }

    return emit(prefix, out, cap);
}

/* ---- contesto al cursore -------------------------------------------------- */

static int word_char(int c) { return isalnum((unsigned char)c) || c == '_'; }

int gmb_ide_complete_context(const char* text, int caret,
                             char* qualifier, int qcap, char* prefix, int pcap)
{
    if (qualifier && qcap > 0) qualifier[0] = '\0';
    if (prefix && pcap > 0) prefix[0] = '\0';
    if (!text || !prefix || pcap <= 0) return 0;

    int len = (int)strlen(text);
    if (caret < 0) caret = 0;
    if (caret > len) caret = len;

    int start = caret;
    while (start > 0 && word_char((unsigned char)text[start - 1])) start--;
    int n = caret - start;
    if (n > pcap - 1) n = pcap - 1;
    memcpy(prefix, text + start, (size_t)n);
    prefix[n] = '\0';

    if (start > 0 && text[start - 1] == '.' && qualifier && qcap > 0) {
        int qs = start - 1;
        while (qs > 0 && word_char((unsigned char)text[qs - 1])) qs--;
        int qn = start - 1 - qs;
        if (qn > qcap - 1) qn = qcap - 1;
        memcpy(qualifier, text + qs, (size_t)qn);
        qualifier[qn] = '\0';
        return qualifier[0] ? 1 : 0;
    }
    return 0;
}

/* Identificatore SOTTO il cursore: la parola INTERA (non solo il prefisso digitato), che
 * e' il simbolo su cui il caret sta — serve al rename. Un numero non e' un identificatore.
 * Ritorna la lunghezza scritta, 0 se il cursore non tocca una parola. */
int gmb_ide_word_at(const char* text, int caret, char* out, int cap)
{
    if (out && cap > 0) out[0] = '\0';
    if (!text || !out || cap <= 0) return 0;
    int len = (int)strlen(text);
    if (caret < 0) caret = 0;
    if (caret > len) caret = len;
    int start = caret;
    while (start > 0 && word_char((unsigned char)text[start - 1])) start--;
    int end = caret;
    while (end < len && word_char((unsigned char)text[end])) end++;
    int n = end - start;
    if (n <= 0 || isdigit((unsigned char)text[start])) return 0;
    if (n > cap - 1) n = cap - 1;
    memcpy(out, text + start, (size_t)n);
    out[n] = '\0';
    return n;
}

/* ---- membri VB6 per tipo di controllo ------------------------------------- */

static const char* const k_common[] = {
    "Name", "Enabled", "Visible", "Left", "Top", "Width", "Height", "Tag",
    "ToolTipText", "Index", "TabIndex", "TabStop", "SetFocus", "Refresh",
    "Move", "ZOrder", "Drag", "DragMode", "DragIcon", "Parent", "Container",
    "hWnd", NULL
};
static const char* const k_form[] = {
    "Caption", "BackColor", "ForeColor", "Font", "BorderStyle", "WindowState",
    "KeyPreview", "MousePointer", "Picture", "Icon", "Show", "Hide", "Print",
    "Cls", "CurrentX", "CurrentY", "Controls", "ActiveControl", "AutoRedraw",
    "ScaleWidth", "ScaleHeight", "ScaleLeft", "ScaleTop", NULL
};
static const char* const k_textbox[] = {
    "Text", "Locked", "MaxLength", "MultiLine", "ScrollBars", "SelStart",
    "SelLength", "SelText", "PasswordChar", "Alignment", "HideSelection",
    "CausesValidation", NULL
};
static const char* const k_button[] = {
    "Caption", "Default", "Cancel", "Value", "Style", "Picture",
    "DownPicture", "DisabledPicture", NULL
};
static const char* const k_check[] = {
    "Caption", "Value", "Style", "Picture", "DownPicture", "DisabledPicture", NULL
};
static const char* const k_combo[] = {
    "Text", "List", "ListIndex", "ListCount", "ItemData", "Sorted", "Style",
    "AddItem", "RemoveItem", "Clear", "TextLength", "Locked", "SelStart",
    "SelLength", "SelText", NULL
};
static const char* const k_listbox[] = {
    "List", "ListIndex", "ListCount", "ItemData", "Sorted", "Style",
    "MultiSelect", "Selected", "AddItem", "RemoveItem", "Clear", "TopIndex",
    "Text", "NewIndex", NULL
};
static const char* const k_label[] = {
    "Caption", "Alignment", "AutoSize", "WordWrap", "BackStyle", "BorderStyle",
    "UseMnemonic", NULL
};
static const char* const k_timer[] = { "Interval", NULL };
static const char* const k_picture[] = {
    "Picture", "AutoSize", "AutoRedraw", "AutoPaint", "Print", "Cls",
    "CurrentX", "CurrentY", "ScaleWidth", "ScaleHeight", "ScaleLeft",
    "ScaleTop", "PaintPicture", "Image", "Line", "Circle", "PSet", NULL
};
static const char* const k_image[] = { "Picture", "Stretch", "BorderStyle", NULL };
static const char* const k_scroll[] = {
    "Value", "Min", "Max", "LargeChange", "SmallChange", NULL
};
static const char* const k_menu[] = { "Caption", "Checked", "Shortcut", "WindowList", NULL };
static const char* const k_frame[] = { "Caption", "BorderStyle", NULL };
static const char* const k_line[] = {
    "X1", "Y1", "X2", "Y2", "BorderColor", "BorderStyle", "BorderWidth", NULL
};
static const char* const k_shape[] = {
    "Shape", "FillColor", "FillStyle", "BorderColor", "BorderStyle",
    "BorderWidth", NULL
};
static const char* const k_filelist[] = {
    "Path", "Pattern", "FileName", "List", "ListIndex", "ListCount",
    "MultiSelect", "Selected", NULL
};
static const char* const k_dirlist[] = { "Path", "List", "ListIndex", "ListCount", NULL };
static const char* const k_drivelist[] = { "Drive", "List", "ListIndex", "ListCount", NULL };

typedef struct {
    const char* type;
    const char* const* members;
} member_entry_t;

static const member_entry_t k_members[] = {
    { "Form",         k_form      },
    { "TextBox",      k_textbox   },
    { "CommandButton", k_button   },
    { "CheckBox",     k_check     },
    { "OptionButton", k_check     },
    { "ComboBox",     k_combo     },
    { "ListBox",      k_listbox   },
    { "Label",        k_label     },
    { "Timer",        k_timer     },
    { "PictureBox",   k_picture   },
    { "Image",        k_image     },
    { "HScrollBar",   k_scroll    },
    { "VScrollBar",   k_scroll    },
    { "Menu",         k_menu      },
    { "Frame",        k_frame     },
    { "Line",         k_line      },
    { "Shape",        k_shape     },
    { "FileListBox",  k_filelist  },
    { "DirListBox",   k_dirlist   },
    { "DriveListBox", k_drivelist }
};

static void add_list(const char* const* list)
{
    for (int i = 0; list[i]; i++) entry_add(list[i]);
}

int gmb_ide_complete_members(const char* type, const char* prefix, char* out, int cap)
{
    if (!out || cap <= 0) return -1;
    entries_reset();
    add_list(k_common);
    if (type && *type) {
        const char* t = type;
        if (!strncasecmp(t, "VB.", 3)) t += 3;
        for (size_t i = 0; i < sizeof(k_members) / sizeof(k_members[0]); i++)
            if (!strcasecmp(t, k_members[i].type)) { add_list(k_members[i].members); break; }
    }
    return emit(prefix, out, cap);
}

int gmb_ide_complete_members_of(const char* object, const char* prefix, char* out, int cap)
{
    const char* type = object ? control_type(object) : NULL;
    return gmb_ide_complete_members(type, prefix, out, cap);
}
