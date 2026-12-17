/* ============================================================================
 * gmb_ide_events.c — eventi VB6 dei controlli e stub dei gestori.
 * Vedi include/gmb_ide_events.h. Nessuno stato globale: solo tabelle statiche.
 * ============================================================================ */
#include "gmb_ide_events.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

/* ---- cataloghi ------------------------------------------------------------- */

/* Eventi comuni a tutti i controlli (ordine VB6, Click per primo). */
static const char* const k_common[] = {
    "Click", "DblClick", "MouseDown", "MouseUp", "MouseMove",
    "KeyDown", "KeyPress", "KeyUp", "GotFocus", "LostFocus",
    "DragDrop", "DragOver", "Validate"
};
/* Finestra (VB.Form): prima gli eventi di ciclo di vita. */
static const char* const k_form[] = {
    "Load", "Unload", "Activate", "Deactivate", "QueryUnload", "Resize", "Paint",
    "Click", "DblClick", "MouseDown", "MouseUp", "MouseMove",
    "KeyDown", "KeyPress", "KeyUp", "GotFocus", "LostFocus"
};
static const char* const k_timer[] = { "Timer" };
static const char* const k_textbox[] = {
    "Change", "KeyPress", "KeyDown", "KeyUp", "Click", "DblClick",
    "MouseDown", "MouseUp", "MouseMove", "GotFocus", "LostFocus", "Validate",
    "DragDrop", "DragOver"
};
/* ComboBox/ListBox (e le liste dei file). */
static const char* const k_list[] = {
    "Click", "DblClick", "Change", "Scroll", "DropDown",
    "KeyDown", "KeyPress", "KeyUp", "GotFocus", "LostFocus"
};
static const char* const k_button[] = {
    "Click", "DblClick", "MouseDown", "MouseUp", "MouseMove",
    "KeyDown", "KeyPress", "KeyUp", "GotFocus", "LostFocus"
};
static const char* const k_check[] = {
    "Click", "MouseDown", "MouseUp", "MouseMove",
    "KeyDown", "KeyPress", "KeyUp", "GotFocus", "LostFocus"
};
static const char* const k_scroll[] = {
    "Change", "Scroll", "KeyDown", "KeyUp", "KeyPress", "GotFocus", "LostFocus"
};
static const char* const k_label[] = {
    "Click", "DblClick", "Change", "MouseDown", "MouseUp", "MouseMove"
};
static const char* const k_picture[] = {
    "Click", "DblClick", "MouseDown", "MouseUp", "MouseMove", "Paint", "Resize",
    "KeyDown", "KeyPress", "KeyUp", "GotFocus", "LostFocus", "DragDrop", "DragOver"
};
static const char* const k_menu[] = { "Click" };

#define NEV(a) ((int)(sizeof(a) / sizeof((a)[0])))

typedef struct {
    const char* type;
    const char* const* evs;
    int n;
} ev_entry_t;

/* Tipo del controllo -> catalogo. Il prefisso "VB." è ignorato al confronto. */
static const ev_entry_t k_types[] = {
    { "Form",          k_form,    NEV(k_form)    },
    { "Timer",         k_timer,   NEV(k_timer)   },
    { "TextBox",       k_textbox, NEV(k_textbox) },
    { "ComboBox",      k_list,    NEV(k_list)    },
    { "ListBox",       k_list,    NEV(k_list)    },
    { "FileListBox",   k_list,    NEV(k_list)    },
    { "DirListBox",    k_list,    NEV(k_list)    },
    { "DriveListBox",  k_list,    NEV(k_list)    },
    { "CommandButton", k_button,  NEV(k_button)  },
    { "CheckBox",      k_check,   NEV(k_check)   },
    { "OptionButton",  k_check,   NEV(k_check)   },
    { "HScrollBar",    k_scroll,  NEV(k_scroll)  },
    { "VScrollBar",    k_scroll,  NEV(k_scroll)  },
    { "Label",         k_label,   NEV(k_label)   },
    { "PictureBox",    k_picture, NEV(k_picture) },
    { "Image",         k_picture, NEV(k_picture) },
    { "Menu",          k_menu,    NEV(k_menu)    }
};

/* Tipo senza prefisso "VB." (puntatore dentro `type`, mai NULL). */
static const char* type_tail(const char* type)
{
    if (!type) return "";
    if (!strncasecmp(type, "VB.", 3)) return type + 3;
    return type;
}

static const ev_entry_t* find_type(const char* type)
{
    const char* t = type_tail(type);
    for (size_t i = 0; i < sizeof(k_types) / sizeof(k_types[0]); i++)
        if (!strcasecmp(t, k_types[i].type)) return &k_types[i];
    return NULL;
}

int gmb_ide_event_count(const char* type)
{
    const ev_entry_t* e = find_type(type);
    return e ? e->n : NEV(k_common);
}

const char* gmb_ide_event_at(const char* type, int i)
{
    const ev_entry_t* e = find_type(type);
    const char* const* evs = e ? e->evs : k_common;
    int n = e ? e->n : NEV(k_common);
    if (i < 0 || i >= n) return NULL;
    return evs[i];
}

const char* gmb_ide_event_default(const char* type)
{
    /* Il designer VB6 mette l'evento di default per primo: unica fonte di verità. */
    const char* e = gmb_ide_event_at(type, 0);
    return e ? e : "Click";
}

/* ---- nomi e stub ----------------------------------------------------------- */

int gmb_ide_handler_name(const char* control, const char* event, char* out, int cap)
{
    if (!out || cap <= 0 || !event || !*event) return -1;
    int n;
    if (control && *control) n = snprintf(out, (size_t)cap, "%s_%s", control, event);
    else n = snprintf(out, (size_t)cap, "%s", event);
    if (n < 0) { out[0] = '\0'; return -1; }
    if (n >= cap) return cap - 1;              /* troncato, ma valido */
    return n;
}

/* Confronto case-insensitive di `name` (lunghezza `nl`) in `s`, con il carattere dopo
 * che deve chiudere il nome (parentesi, spazio, fine riga, commento). */
static int name_at(const char* s, const char* name, int nl)
{
    if (strncasecmp(s, name, (size_t)nl) != 0) return 0;
    char after = s[nl];
    return after == '\0' || after == '(' || after == ' ' || after == '\t' ||
           after == '\r' || after == '\n' || after == '\'';
}

int gmb_ide_handler_find(const char* text, const char* control, const char* event)
{
    if (!text || !event || !*event) return -1;
    char name[256];
    int nl = gmb_ide_handler_name(control, event, name, sizeof(name));
    if (nl < 0) return -1;

    const char* p = text;
    while (*p) {
        const char* line = p;
        while (*p && *p != '\n') p++;
        const char* s = line;
        while (*s == ' ' || *s == '\t') s++;
        if (!strncasecmp(s, "private", 7) && (s[7] == ' ' || s[7] == '\t')) {
            s += 7;
            while (*s == ' ' || *s == '\t') s++;
        } else if (!strncasecmp(s, "public", 6) && (s[6] == ' ' || s[6] == '\t')) {
            s += 6;
            while (*s == ' ' || *s == '\t') s++;
        }
        if (!strncasecmp(s, "sub", 3) && (s[3] == ' ' || s[3] == '\t')) {
            s += 3;
            while (*s == ' ' || *s == '\t') s++;
            if (name_at(s, name, nl)) return (int)(s - text);
        }
        if (*p == '\n') p++;
    }
    return -1;
}

/* Copia `s` in `out` tenendo `*pos` come lunghezza VIRTUALE (anche oltre cap, così la
 * lunghezza risultante è quella vera). Non scrive mai oltre cap-1. */
static void put(char* out, int cap, int* pos, const char* s)
{
    for (; *s; s++) {
        if (*pos < cap - 1) out[*pos] = *s;
        (*pos)++;
    }
    out[*pos < cap ? *pos : cap - 1] = '\0';
}

int gmb_ide_handler_insert(char* out, int cap, const char* text,
                           const char* control, const char* event,
                           int* cursor, int* added)
{
    if (!out || cap <= 0 || !event || !*event) return -1;
    if (added) *added = 0;
    if (cursor) *cursor = 0;

    char name[256];
    int nl = gmb_ide_handler_name(control, event, name, sizeof(name));
    if (nl < 0) return -1;

    int at = gmb_ide_handler_find(text, control, event);
    if (at >= 0) {
        int pos = 0;
        put(out, cap, &pos, text);
        if (cursor) {
            int e = at;                        /* fine riga della firma esistente */
            while (e < pos && out[e] != '\n') e++;
            *cursor = e < cap - 1 ? e : cap - 1;
        }
        return pos < cap - 1 ? pos : cap - 1;
    }

    int pos = 0;
    put(out, cap, &pos, text ? text : "");
    int w = pos < cap - 1 ? pos : cap - 1;
    if (w == 0 || out[w - 1] != '\n') put(out, cap, &pos, "\n");
    put(out, cap, &pos, "\nPrivate Sub ");
    int name_off = pos;
    put(out, cap, &pos, name);
    put(out, cap, &pos, "()\n\nEnd Sub\n");

    if (cursor) {
        int c = name_off + nl + 2;             /* subito dopo "()" */
        *cursor = c < cap - 1 ? c : cap - 1;
    }
    if (added) *added = 1;
    return pos < cap - 1 ? pos : cap - 1;
}
