/*
 * A small JSON reader for mod.json and hotkeys.json. It takes JSON as RFC 8259 has it, and
 * nothing else: objects, arrays, strings (no raw control characters; only JSON's escapes), true,
 * false, null and numbers. A number is kept as an int: its fraction dropped, an exponent
 * applied, and clamped to the int range. Values live in a static arena that each json_parse
 * starts over.
 */
#include "launcher.h"

static char arena[1 << 19];
static int arena_used;

typedef struct {
    const char *p, *end;
    int failed;
} Parser;

static void *alloc(int bytes)
{
    bytes = (bytes + 7) & ~7;
    if (arena_used + bytes > (int)sizeof arena)
        return NULL;
    void *block = arena + arena_used;
    arena_used += bytes;
    char *c = block;
    for (int i = 0; i < bytes; i++)
        c[i] = 0;
    return block;
}

static void skip_space(Parser *s)
{
    while (s->p < s->end && (*s->p == ' ' || *s->p == '\t' || *s->p == '\n' || *s->p == '\r'))
        s->p++;
}

static int hex4(const char *p)
{
    int value = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                    c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0)
            return -1;
        value = value * 16 + digit;
    }
    return value;
}

static char *put_utf8(char *o, unsigned cp)
{
    if (cp < 0x80) {
        *o++ = (char)cp;
    } else if (cp < 0x800) {
        *o++ = (char)(0xC0 | (cp >> 6));
        *o++ = (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        *o++ = (char)(0xE0 | (cp >> 12));
        *o++ = (char)(0x80 | ((cp >> 6) & 0x3F));
        *o++ = (char)(0x80 | (cp & 0x3F));
    } else {
        *o++ = (char)(0xF0 | (cp >> 18));
        *o++ = (char)(0x80 | ((cp >> 12) & 0x3F));
        *o++ = (char)(0x80 | ((cp >> 6) & 0x3F));
        *o++ = (char)(0x80 | (cp & 0x3F));
    }
    return o;
}

/* At the opening quote. The unescaped text is never longer than the escaped one. */
static const char *parse_string(Parser *s)
{
    const char *q = ++s->p;
    while (q < s->end && *q != '"') {
        if ((unsigned char)*q < 0x20) {     /* a raw control character, such as a line break */
            s->p = q;
            s->failed = 1;
            return NULL;
        }
        q += (*q == '\\' && q + 1 < s->end) ? 2 : 1;
    }
    if (q >= s->end) {
        s->failed = 1;
        return NULL;
    }
    char *out = alloc((int)(q - s->p) + 1), *o = out;
    if (!out) {
        s->failed = 1;
        return NULL;
    }
    while (s->p < q) {
        char c = *s->p++;
        if (c != '\\') {
            *o++ = c;
            continue;
        }
        c = *s->p++;
        switch (c) {
        case '"': case '\\': case '/': *o++ = c; break;
        case 'n': *o++ = '\n'; break;
        case 't': *o++ = '\t'; break;
        case 'r': *o++ = '\r'; break;
        case 'b': *o++ = '\b'; break;
        case 'f': *o++ = '\f'; break;
        case 'u': {
            int cp = q - s->p >= 4 ? hex4(s->p) : -1;
            if (cp < 0) {
                s->failed = 1;
                return NULL;
            }
            s->p += 4;
            if (cp >= 0xD800 && cp < 0xDC00 && q - s->p >= 6 && s->p[0] == '\\' && s->p[1] == 'u') {
                int low = hex4(s->p + 2);
                if (low >= 0xDC00 && low < 0xE000) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    s->p += 6;
                }
            }
            if (cp >= 0xD800 && cp < 0xE000)
                cp = 0xFFFD;                /* half a surrogate pair: no character of its own */
            o = put_utf8(o, (unsigned)cp);
            break;
        }
        default:                            /* not an escape JSON has */
            s->p -= 2;
            s->failed = 1;
            return NULL;
        }
    }
    *o = 0;
    s->p = q + 1;
    return out;
}

static int literal(Parser *s, const char *word)
{
    int i = 0;
    while (word[i] && s->p + i < s->end && s->p[i] == word[i])
        i++;
    if (word[i])
        return 0;
    s->p += i;
    return 1;
}

/* A number by JSON's grammar, -?(0|[1-9][0-9]*)(.[0-9]+)?([eE][+-]?[0-9]+)?, as an int: the
 * fraction dropped, the exponent applied, clamped to the int range. 0 when it is not one. */
static int parse_number(Parser *s, int *out)
{
    const char *p = s->p, *end = s->end;
    int negative = *p == '-';
    if (negative)
        p++;
    const char *digits = p;
    if (p >= end || *p < '0' || *p > '9')
        return 0;
    if (*p == '0')
        p++;                                /* no other digit may follow a leading 0 */
    else
        while (p < end && *p >= '0' && *p <= '9')
            p++;
    int int_len = (int)(p - digits), frac_len = 0, exponent = 0;
    const char *fraction = p;
    if (p < end && *p == '.') {
        fraction = ++p;
        while (p < end && *p >= '0' && *p <= '9')
            p++;
        frac_len = (int)(p - fraction);
        if (!frac_len)
            return 0;
    }
    if (p < end && (*p == 'e' || *p == 'E')) {
        p++;
        int exp_negative = 0;
        if (p < end && (*p == '+' || *p == '-'))
            exp_negative = *p++ == '-';
        if (p >= end || *p < '0' || *p > '9')
            return 0;
        for (; p < end && *p >= '0' && *p <= '9'; p++)
            if (exponent < 10000)
                exponent = exponent * 10 + (*p - '0');
        if (exp_negative)
            exponent = -exponent;
    }
    s->p = p;
    /* The integer part is the first int_len + exponent of the digits, the fraction's after the
     * integer's, with zeros past their end. */
    unsigned limit = negative ? 0x80000000u : 0x7FFFFFFFu, value = 0;
    for (int i = 0; i < int_len + exponent; i++) {
        unsigned digit = i < int_len ? (unsigned)(digits[i] - '0')
                         : i - int_len < frac_len ? (unsigned)(fraction[i - int_len] - '0')
                                                  : 0;
        if (value > (limit - digit) / 10) {
            value = limit;
            break;
        }
        value = value * 10 + digit;
    }
    *out = negative ? (int)(0u - value) : (int)value;
    return 1;
}

static Json *parse_value(Parser *s, int depth)
{
    skip_space(s);
    if (s->p >= s->end || depth > 32) {
        s->failed = 1;
        return NULL;
    }
    Json *value = alloc(sizeof(Json));
    if (!value) {
        s->failed = 1;
        return NULL;
    }
    char c = *s->p;
    if (c == '{' || c == '[') {
        char close = c == '{' ? '}' : ']';
        value->type = c == '{' ? JSON_OBJECT : JSON_ARRAY;
        s->p++;
        Json **tail = &value->child;
        skip_space(s);
        if (s->p < s->end && *s->p == close) {
            s->p++;
            return value;
        }
        for (;;) {
            const char *key = NULL;
            if (value->type == JSON_OBJECT) {
                skip_space(s);
                if (s->p >= s->end || *s->p != '"' || !(key = parse_string(s))) {
                    s->failed = 1;
                    return NULL;
                }
                skip_space(s);
                if (s->p >= s->end || *s->p++ != ':') {
                    s->failed = 1;
                    return NULL;
                }
            }
            Json *member = parse_value(s, depth + 1);
            if (!member)
                return NULL;
            member->key = key;
            *tail = member;
            tail = &member->next;
            skip_space(s);
            if (s->p < s->end && *s->p == ',') {
                s->p++;
                continue;
            }
            if (s->p < s->end && *s->p == close) {
                s->p++;
                return value;
            }
            s->failed = 1;
            return NULL;
        }
    }
    if (c == '"') {
        value->type = JSON_STRING;
        value->string = parse_string(s);
        return s->failed ? NULL : value;
    }
    if (literal(s, "true")) {
        value->type = JSON_BOOL;
        value->number = 1;
        return value;
    }
    if (literal(s, "false")) {
        value->type = JSON_BOOL;
        return value;
    }
    if (literal(s, "null"))
        return value;
    if (c == '-' || (c >= '0' && c <= '9')) {
        value->type = JSON_NUMBER;
        if (parse_number(s, &value->number))
            return value;
    }
    s->failed = 1;
    return NULL;
}

Json *json_parse(const char *text, int length, int *error_line)
{
    arena_used = 0;
    if (length >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB &&
        (unsigned char)text[2] == 0xBF) {
        text += 3;
        length -= 3;
    }
    Parser s = {text, text + length, 0};
    Json *root = parse_value(&s, 0);
    if (!s.failed) {
        skip_space(&s);
        if (s.p < s.end)
            s.failed = 1;                   /* something after the value */
    }
    if (s.failed && error_line) {
        *error_line = 1;
        for (const char *c = text; c < s.p && c < s.end; c++)
            *error_line += *c == '\n';
    }
    return s.failed ? NULL : root;
}

static int same_key(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

Json *json_get(const Json *object, const char *key)
{
    if (!object || object->type != JSON_OBJECT)
        return NULL;
    for (Json *member = object->child; member; member = member->next)
        if (same_key(member->key, key))
            return member;
    return NULL;
}

int json_int(const Json *value, int fallback)
{
    return value && (value->type == JSON_NUMBER || value->type == JSON_BOOL) ? value->number : fallback;
}

int json_wstr(const Json *value, WCHAR *out, int cap)
{
    if (!value || value->type != JSON_STRING)
        return 0;
    utf8_to_wide(value->string, out, cap);
    return 1;
}
