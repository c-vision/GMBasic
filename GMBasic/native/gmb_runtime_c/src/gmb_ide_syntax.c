/* gmb_ide_syntax.c — tokenizzatore BASIC condiviso (GUI + TUI).
 *
 * Stessa logica che l'editor GUI aveva in vb_code.c: le liste sono qui l'unica
 * sorgente. Un commento comincia con ' ovunque o con Rem a inizio riga; una
 * stringa e' delimitata da " con "" come escape; i numeri includono decimali,
 * esponente e &H; un identificatore seguito da '(' e' una chiamata di funzione.
 */
#include "gmb_ide_syntax.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static const char *const g_keywords[] = {
    "Private", "Public", "Friend", "Static", "Sub", "Function", "Property",
    "Get", "Let", "Set", "End", "If", "Then", "Else", "ElseIf", "For", "Each",
    "To", "Step", "Next", "Do", "Loop", "While", "Wend", "Until", "Select",
    "Case", "Is", "With", "Dim", "ReDim", "Preserve", "As", "New", "Type",
    "Enum", "Const", "Declare", "Lib", "Alias", "ByVal", "ByRef", "Optional",
    "ParamArray", "Exit", "GoTo", "GoSub", "Return", "Call", "On", "Error",
    "Resume", "Err", "RaiseEvent", "Event", "Implements", "Option", "Explicit",
    "Base", "Compare", "Text", "Binary", "Me", "MyBase", "MyClass", "Nothing",
    "Null", "Empty", "True", "False", "And", "Or", "Not", "Xor", "Eqv", "Imp",
    "Mod", "Like", "In", "Attribute", "DefInt", "DefLng", "DefStr", "DefBool",
    "DefObj", "DefVar", "Load", "Unload", "Print", "Write", "Open", "Close",
    "Input", "Line", "Get", "Put", "Lock", "Unlock", "Seek", "Width", "Name",
    "Kill", "MkDir", "RmDir", "ChDir", "ChDrive", "FileCopy", "Dir", "Append",
    "Continue", "Data", "Restore", "Run", "Stop", "Randomize", "Rem",
    "Interface", "Override", "Protected", "Virtual", "Local", "Global",
    "Namespace", "Import", "Require", "Class", "Inherits", "Generator", "Yield",
    "Try", "Catch", "Finally", "EndTry", "Swap", "LineInput", "Delete",
    "Screen", "Window", "Control", "Controls", "Mouse", "Joy", "Tui", "AI", "LLM",
    "Train", "Torch", "Vector", "Matrix", "Chart", "DBF", "ISAM", "SPEED", "SQL",
    "RDD", "Ledger", "Net", "Http", "Json", "Crypto", "Finance", "Stats", "Geom",
    "TimeSeries", "Signal", "Compression", "Grep", "Package", "Browser", "Computer",
    "Agent", "Tool", "MCP", "GPU", "MLX", NULL
};

static const char *const g_types[] = {
    "Integer", "Long", "Single", "Double", "String", "Boolean", "Byte",
    "Currency", "Date", "Variant", "Object", "Decimal", "Any", "Form",
    "Control", "Collection", NULL
};

static const char *const g_builtins[] = {
    "MsgBox", "InputBox", "Len", "Trim", "LTrim", "RTrim", "Mid", "Left",
    "Right", "UCase", "LCase", "CStr", "CInt", "CLng", "CDbl", "CSng", "CBool",
    "CByte", "CCur", "CDate", "Val", "Asc", "Chr", "Format", "Now", "Date",
    "Time", "IsNull", "IsEmpty", "IsNumeric", "IsObject", "IsMissing", "Shell",
    "DoEvents", "Beep", "Randomize", "Rnd", "Abs", "Sgn", "Int", "Fix", "Round",
    "Sqr", "Sin", "Cos", "Tan", "Log", "Exp", "Array", "Split", "Join",
    "Replace", "InStr", "InStrRev", "Space", "Tab", "Spc", "Choose", "IIf",
    "Switch", "TypeName", "VarType", "CreateObject", "GetObject", "Environ",
    "Command", "CurDir", "AppActivate", "SendKeys", "SavePicture", "LoadPicture",
    "Load", "Unload", NULL
};

static const char *const g_constants[] = {
    "vbCrLf", "vbCr", "vbLf", "vbTab", "vbNullString", "vbNullChar",
    "vbBack", "vbFormFeed", "vbVerticalTab", "vbOKOnly", "vbOKCancel",
    "vbYesNo", "vbYesNoCancel", "vbAbortRetryIgnore", "vbRetryCancel",
    "vbCritical", "vbQuestion", "vbExclamation", "vbInformation",
    "vbDefaultButton1", "vbDefaultButton2", "vbDefaultButton3",
    "vbDefaultButton4", "vbYes", "vbNo", "vbOK", "vbCancel", "vbAbort",
    "vbRetry", "vbIgnore", "vbModal", "vbModeless", "vbNormal",
    "vbMinimized", "vbMaximized", "vbHide", "vbUnchecked", "vbChecked",
    "vbGrayed", "vbBlack", "vbWhite", "vbRed", "vbGreen", "vbBlue",
    "vbYellow", "vbMagenta", "vbCyan", "vbTextCompare", "vbBinaryCompare",
    "vbApplicationModal", "vbSystemModal", "vbLeftButton", "vbRightButton",
    "vbMiddleButton", "vbObjectError", NULL
};

static int eq_ci(const char *a, const char *b, size_t len)
{
    size_t i;
    for (i = 0; i < len; i++) {
        if (!b[i]) return 0;
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return 0;
    }
    return b[len] == '\0';
}

static int in_list(const char *word, size_t len, const char *const *list)
{
    int i;
    for (i = 0; list[i]; i++) {
        if (eq_ci(word, list[i], len)) return 1;
    }
    return 0;
}

static int is_constant_word(const char *word, size_t len)
{
    if (in_list(word, len, g_constants)) return 1;
    if (len > 2 && (word[0] == 'v' || word[0] == 'V') && (word[1] == 'b' || word[1] == 'B') &&
        isupper((unsigned char)word[2])) return 1;
    if (len > 2 && (word[0] == 'a' || word[0] == 'A') && (word[1] == 'd' || word[1] == 'D') &&
        isupper((unsigned char)word[2])) return 1;
    return 0;
}

void gmb_ide_syn_init(gmb_ide_syn_spans_t *spans)
{
    if (!spans) return;
    spans->items = NULL;
    spans->count = 0;
    spans->cap = 0;
}

void gmb_ide_syn_free(gmb_ide_syn_spans_t *spans)
{
    if (!spans) return;
    free(spans->items);
    gmb_ide_syn_init(spans);
}

static void push_span(gmb_ide_syn_spans_t *out, size_t start, size_t len, int cls, int *oom)
{
    if (len == 0) return;
    if (out->count == out->cap) {
        size_t ncap = out->cap ? out->cap * 2 : 128;
        gmb_ide_syn_span_t *items =
            (gmb_ide_syn_span_t *)realloc(out->items, ncap * sizeof(gmb_ide_syn_span_t));
        if (!items) { *oom = 1; return; }
        out->items = items;
        out->cap = ncap;
    }
    out->items[out->count].start = start;
    out->items[out->count].len = len;
    out->items[out->count].cls = cls;
    out->count++;
}

int gmb_ide_syntax_spans(const char *text, size_t len, gmb_ide_syn_spans_t *out)
{
    size_t i = 0;
    int line_start = 1;
    int oom = 0;
    if (!out) return 0;
    out->count = 0;
    if (!text) return 1;

    while (i < len && !oom) {
        unsigned char c = (unsigned char)text[i];
        if (c == '\n') {
            line_start = 1;
            i++;
            continue;
        }
        if (isspace(c)) {
            i++;
            continue;
        }
        if (c == '\'') {
            size_t start = i;
            while (i < len && text[i] != '\n') i++;
            push_span(out, start, i - start, GMB_IDE_SYN_COMMENT, &oom);
            line_start = 0;
            continue;
        }
        if (line_start && len - i >= 3 && eq_ci(text + i, "Rem", 3) &&
            (i + 3 == len || isspace((unsigned char)text[i + 3]) || text[i + 3] == '\'')) {
            size_t start = i;
            while (i < len && text[i] != '\n') i++;
            push_span(out, start, i - start, GMB_IDE_SYN_COMMENT, &oom);
            line_start = 0;
            continue;
        }
        if (c == '"') {
            size_t start = i;
            i++;
            while (i < len) {
                if (text[i] == '"' && i + 1 < len && text[i + 1] == '"') {
                    i += 2;
                    continue;
                }
                if (text[i] == '"') { i++; break; }
                if (text[i] == '\n') break;
                i++;
            }
            push_span(out, start, i - start, GMB_IDE_SYN_STRING, &oom);
            line_start = 0;
            continue;
        }
        if (isdigit(c) || (c == '&' && i + 1 < len && (text[i + 1] == 'H' || text[i + 1] == 'h'))) {
            size_t start = i;
            if (c == '&') {
                i += 2;
                while (i < len && (isxdigit((unsigned char)text[i]) || text[i] == '&')) i++;
            } else {
                while (i < len && (isdigit((unsigned char)text[i]) || text[i] == '.')) i++;
                if (i < len && (text[i] == 'e' || text[i] == 'E')) {
                    i++;
                    if (i < len && (text[i] == '+' || text[i] == '-')) i++;
                    while (i < len && isdigit((unsigned char)text[i])) i++;
                }
            }
            push_span(out, start, i - start, GMB_IDE_SYN_NUMBER, &oom);
            line_start = 0;
            continue;
        }
        if (isalpha(c) || c == '_') {
            size_t start = i;
            size_t word_len;
            int cls = GMB_IDE_SYN_DEFAULT;
            while (i < len && (isalnum((unsigned char)text[i]) || text[i] == '_')) i++;
            if (i < len && (text[i] == '$' || text[i] == '%' || text[i] == '&' ||
                            text[i] == '!' || text[i] == '#' || text[i] == '@')) i++;
            word_len = i - start;
            if (in_list(text + start, word_len, g_keywords)) cls = GMB_IDE_SYN_KEYWORD;
            else if (in_list(text + start, word_len, g_types)) cls = GMB_IDE_SYN_TYPE;
            else if (in_list(text + start, word_len, g_builtins)) cls = GMB_IDE_SYN_FUNCTION;
            else if (is_constant_word(text + start, word_len)) cls = GMB_IDE_SYN_CONSTANT;
            else {
                size_t j = i;
                while (j < len && isspace((unsigned char)text[j])) j++;
                if (j < len && text[j] == '(') cls = GMB_IDE_SYN_FUNCTION;
            }
            if (cls != GMB_IDE_SYN_DEFAULT) push_span(out, start, word_len, cls, &oom);
            line_start = 0;
            continue;
        }
        if (c == '=' || c == '<' || c == '>' || c == '+' || c == '-' || c == '*' ||
            c == '/' || c == '\\' || c == '^' || c == '&') {
            size_t start = i;
            i++;
            if (i < len && (text[i] == '=' || (c == '<' && text[i] == '>')) &&
                (c == '<' || c == '>' || c == '=')) i++;
            push_span(out, start, i - start, GMB_IDE_SYN_OPERATOR, &oom);
            line_start = 0;
            continue;
        }
        line_start = 0;
        i++;
    }
    if (oom) { out->count = 0; return 0; }
    return 1;
}

int gmb_ide_syntax_line(const char *line, int len, unsigned char *out_cls, int cap)
{
    static gmb_ide_syn_spans_t scratch;
    int n;
    if (!out_cls || cap <= 0) return 0;
    if (!line || len < 0) len = 0;
    if (len > cap) len = cap;
    memset(out_cls, 0, (size_t)cap);
    if (len == 0) return 0;
    if (!gmb_ide_syntax_spans(line, (size_t)len, &scratch)) return 0;
    for (size_t k = 0; k < scratch.count; k++) {
        size_t s = scratch.items[k].start;
        size_t e = s + scratch.items[k].len;
        if (e > (size_t)len) e = (size_t)len;
        for (size_t p = s; p < e; p++) out_cls[p] = (unsigned char)scratch.items[k].cls;
    }
    n = len;
    return n;
}

int gmb_ide_syntax_word_class(const char *word, size_t len)
{
    if (!word || len == 0) return GMB_IDE_SYN_DEFAULT;
    if (in_list(word, len, g_keywords)) return GMB_IDE_SYN_KEYWORD;
    if (in_list(word, len, g_types)) return GMB_IDE_SYN_TYPE;
    if (in_list(word, len, g_builtins)) return GMB_IDE_SYN_FUNCTION;
    if (is_constant_word(word, len)) return GMB_IDE_SYN_CONSTANT;
    return GMB_IDE_SYN_DEFAULT;
}

/* Catalogo delle parole per il completamento: la STESSA lista dell'evidenziazione,
 * così un host non tiene una seconda copia delle parole chiave. `cls` è
 * gmb_ide_syn_class_t (KEYWORD/TYPE/FUNCTION/CONSTANT); DEFAULT non è un catalogo. */
int gmb_ide_syntax_word_count(int cls)
{
    const char *const *list;
    int i;
    switch (cls) {
        case GMB_IDE_SYN_KEYWORD:  list = g_keywords;  break;
        case GMB_IDE_SYN_TYPE:     list = g_types;     break;
        case GMB_IDE_SYN_FUNCTION: list = g_builtins;  break;
        case GMB_IDE_SYN_CONSTANT: list = g_constants; break;
        default: return 0;
    }
    for (i = 0; list[i]; i++) { }
    return i;
}

const char *gmb_ide_syntax_word_at(int cls, int i)
{
    const char *const *list;
    switch (cls) {
        case GMB_IDE_SYN_KEYWORD:  list = g_keywords;  break;
        case GMB_IDE_SYN_TYPE:     list = g_types;     break;
        case GMB_IDE_SYN_FUNCTION: list = g_builtins;  break;
        case GMB_IDE_SYN_CONSTANT: list = g_constants; break;
        default: return NULL;
    }
    if (i < 0) return NULL;
    for (int k = 0; k <= i; k++) if (!list[k]) return NULL;
    return list[i];
}
