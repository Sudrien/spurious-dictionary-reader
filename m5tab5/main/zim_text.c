/*
 * zim_text.c -- zim_html_text(): a Kiwix page (mwoffliner's MediaWiki
 * HTML) as text for a 320 px screen. What tools/zim2stardict.py keeps
 * when it converts (its 0007), done at read time: the article body only,
 * no skin, navboxes, audio tables or edit links. Not a parser; malformed
 * input comes out as text.
 *
 * SPDX-License-Identifier: MIT
 */
#include "zim.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ASCII classes, as <ctype.h>'s in the C locale, without its _ctype_
 * table: the Tab5's boxed ELF cannot import it (feckless_box_libc). */
static bool a_digit(int c) {
    return c >= '0' && c <= '9';
}
static bool a_xdigit(int c) {
    return a_digit(c) || ((c | 0x20) >= 'a' && (c | 0x20) <= 'f');
}
static bool a_alpha(int c) {
    return (c | 0x20) >= 'a' && (c | 0x20) <= 'z';
}
static bool a_alnum(int c) {
    return a_digit(c) || a_alpha(c);
}
static bool a_space(int c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}
static int a_lower(int c) {
    return c >= 'A' && c <= 'Z' ? c | 0x20 : c;
}

typedef struct {
    char* s;
    size_t n, cap;
    bool oom;
} out_t;

static void put(out_t* o, const char* s, size_t n) {
    if (o->oom)
        return;
    if (o->n + n + 1 > o->cap) {
        size_t cap = o->cap ? o->cap * 2 : 4096;
        while (cap < o->n + n + 1)
            cap *= 2;
        char* t = realloc(o->s, cap);
        if (!t) {
            o->oom = true;
            return;
        }
        o->s = t;
        o->cap = cap;
    }
    memcpy(o->s + o->n, s, n);
    o->n += n;
    o->s[o->n] = 0;
}

static char last(const out_t* o) {
    return o->n ? o->s[o->n - 1] : '\n';
}

static void newline(out_t* o) {
    if (last(o) != '\n')
        put(o, "\n", 1);
}

static void blank_line(out_t* o) {
    newline(o);
    if (o->n >= 2 && o->s[o->n - 2] != '\n')
        put(o, "\n", 1);
}

static void space(out_t* o) {
    const char c = last(o);
    if (c != '\n' && c != ' ')
        put(o, " ", 1);
}

static void put_utf8(out_t* o, uint32_t cp) {
    char b[4];
    size_t n;
    if (cp < 0x80) {
        b[0] = (char)cp;
        n = 1;
    }
    else if (cp < 0x800) {
        b[0] = (char)(0xC0 | cp >> 6);
        b[1] = (char)(0x80 | (cp & 0x3F));
        n = 2;
    }
    else if (cp < 0x10000) {
        b[0] = (char)(0xE0 | cp >> 12);
        b[1] = (char)(0x80 | (cp >> 6 & 0x3F));
        b[2] = (char)(0x80 | (cp & 0x3F));
        n = 3;
    }
    else if (cp < 0x110000) {
        b[0] = (char)(0xF0 | cp >> 18);
        b[1] = (char)(0x80 | (cp >> 12 & 0x3F));
        b[2] = (char)(0x80 | (cp >> 6 & 0x3F));
        b[3] = (char)(0x80 | (cp & 0x3F));
        n = 4;
    }
    else {
        return;
    }
    if (cp == 0xA0) {
        space(o);
        return;
    }
    put(o, b, n);
}

/* An entity at s (s[0] == '&'): how many bytes it took, 0 if none. */
static size_t entity(out_t* o, const char* s, size_t n) {
    static const struct {
        const char* name;
        uint32_t cp;
    } names[] = {
        {"amp", '&'},       {"lt", '<'},       {"gt", '>'},       {"quot", '"'},      {"apos", '\''},
        {"nbsp", 0xA0},     {"ndash", 0x2013}, {"mdash", 0x2014}, {"hellip", 0x2026}, {"lsquo", 0x2018},
        {"rsquo", 0x2019},  {"ldquo", 0x201C}, {"rdquo", 0x201D}, {"middot", 0xB7},   {"times", 0xD7},
        {"minus", 0x2212},  {"laquo", 0xAB},   {"raquo", 0xBB},   {"deg", 0xB0},      {"copy", 0xA9},
        {"thinsp", 0x2009}, {"zwj", 0x200D},   {"zwnj", 0x200C},  {"shy", 0xAD},
    };
    const char* semi = memchr(s, ';', n < 12 ? n : 12);
    if (!semi)
        return 0;
    const size_t len = (size_t)(semi - s) + 1;
    if (s[1] == '#') {
        uint32_t cp = 0;
        bool hex = s[2] == 'x' || s[2] == 'X';
        for (const char* p = s + (hex ? 3 : 2); p < semi; p++) {
            const int c = (unsigned char)*p;
            if (hex && a_xdigit(c))
                cp = cp * 16 + (uint32_t)(a_digit(c) ? c - '0' : (c | 0x20) - 'a' + 10);
            else if (!hex && a_digit(c))
                cp = cp * 10 + (uint32_t)(c - '0');
            else
                return 0;
            if (cp > 0x10FFFF)
                return 0;
        }
        if (cp != 0xAD)
            put_utf8(o, cp); /* a soft hyphen is not shown */
        return len;
    }
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        const size_t l = strlen(names[i].name);
        if (l == len - 2 && !memcmp(s + 1, names[i].name, l)) {
            if (names[i].cp == 0xAD || names[i].cp == 0x200D || names[i].cp == 0x200C)
                return len;
            put_utf8(o, names[i].cp);
            return len;
        }
    }
    return 0;
}

/* Elements left out with everything in them. */
static bool skipped_tag(const char* tag) {
    static const char* const tags[] = {
        "head", "script", "style", "noscript", "template", "svg", "math", "audio", "video", "figure"};
    for (size_t i = 0; i < sizeof tags / sizeof *tags; i++)
        if (!strcmp(tag, tags[i]))
            return true;
    return false;
}

/* ... and elements of these classes: MediaWiki's furniture. */
static bool skipped_class(const char* attrs, size_t n) {
    static const char* const classes[] = {"mw-editsection",
                                          "audiotable",
                                          "reference",
                                          "mw-references-wrap",
                                          "navbox",
                                          "noprint",
                                          "mw-empty-elt",
                                          "metadata",
                                          "mw-cite-backlink",
                                          "catlinks",
                                          "thumb",
                                          "infobox",
                                          "sistersitebox",
                                          "toc"};
    const char* c = NULL;
    for (size_t i = 0; i + 6 <= n; i++)
        if (!memcmp(attrs + i, "class=", 6)) {
            c = attrs + i + 6;
            break;
        }
    if (!c)
        return false;
    const char q = *c == '"' || *c == '\'' ? *c++ : ' ';
    const char* e = c;
    while (e < attrs + n && *e != q && *e != '>')
        e++;
    for (const char* w = c; w < e;) {
        while (w < e && *w == ' ')
            w++;
        const char* we = w;
        while (we < e && *we != ' ')
            we++;
        for (size_t i = 0; i < sizeof classes / sizeof *classes; i++)
            if ((size_t)(we - w) == strlen(classes[i]) && !memcmp(w, classes[i], (size_t)(we - w)))
                return true;
        w = we;
    }
    return false;
}

static bool is_void(const char* tag) {
    static const char* const tags[] = {
        "br", "img", "meta", "link", "input", "hr", "wbr", "source", "area", "col", "track", "base"};
    for (size_t i = 0; i < sizeof tags / sizeof *tags; i++)
        if (!strcmp(tag, tags[i]))
            return true;
    return false;
}

#define MAX_LISTS 16

typedef struct {
    out_t o;
    /* ol counters by depth (0: a ul) */
    int list[MAX_LISTS];
    int depth;
    bool first_cell;
} state_t;

static void open_tag(state_t* st, const char* tag) {
    out_t* o = &st->o;
    if (tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6' && !tag[2]) {
        blank_line(o);
    }
    else if (!strcmp(tag, "p") || !strcmp(tag, "div") || !strcmp(tag, "section") ||
             !strcmp(tag, "blockquote") || !strcmp(tag, "dl") || !strcmp(tag, "table") ||
             !strcmp(tag, "dt")) {
        newline(o);
    }
    else if (!strcmp(tag, "ol") || !strcmp(tag, "ul")) {
        newline(o);
        if (st->depth < MAX_LISTS)
            st->list[st->depth] = tag[0] == 'o' ? 1 : 0;
        st->depth++;
    }
    else if (!strcmp(tag, "li")) {
        newline(o);
        const int d = st->depth > 0 ? st->depth - 1 : 0;
        for (int i = 0; i < d; i++)
            put(o, "  ", 2);
        if (st->depth > 0 && st->depth <= MAX_LISTS && st->list[d] > 0) {
            char num[16];
            const int k = st->list[d]++;
            int len = 0;
            char rev[12];
            int v = k;
            do {
                rev[len++] = (char)('0' + v % 10);
                v /= 10;
            } while (v && len < 11);
            for (int i = 0; i < len; i++)
                num[i] = rev[len - 1 - i];
            num[len++] = '.';
            num[len++] = ' ';
            put(o, num, (size_t)len);
        }
        else {
            put(o, "- ", 2);
        }
    }
    else if (!strcmp(tag, "dd")) {
        newline(o);
        put(o, "    ", 4);
    }
    else if (!strcmp(tag, "tr")) {
        newline(o);
        st->first_cell = true;
    }
    else if (!strcmp(tag, "td") || !strcmp(tag, "th")) {
        if (!st->first_cell)
            put(o, "  ", 2);
        st->first_cell = false;
    }
    else if (!strcmp(tag, "br")) {
        newline(o);
    }
}

static void close_tag(state_t* st, const char* tag) {
    out_t* o = &st->o;
    if (tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6' && !tag[2]) {
        newline(o);
    }
    else if (!strcmp(tag, "ol") || !strcmp(tag, "ul")) {
        if (st->depth > 0)
            st->depth--;
        newline(o);
    }
    else if (!strcmp(tag, "p")) {
        blank_line(o); /* paragraphs apart, as a browser shows them */
    }
    else if (!strcmp(tag, "li") || !strcmp(tag, "dd") || !strcmp(tag, "dt") || !strcmp(tag, "div") ||
             !strcmp(tag, "table") || !strcmp(tag, "tr") || !strcmp(tag, "blockquote") ||
             !strcmp(tag, "section")) {
        newline(o);
    }
}

/* The tag at s[0] == '<': its lower-cased name into tag, whether it
 * closes, and where it ends (just past '>'), or 0 if it does not. */
static size_t scan_tag(const char* s,
                       size_t n,
                       char* tag,
                       size_t tag_len,
                       bool* closing,
                       const char** attrs,
                       size_t* attrs_len) {
    const char* e = memchr(s, '>', n);
    if (!e)
        return 0;
    const char* p = s + 1;
    *closing = *p == '/';
    if (*closing)
        p++;
    size_t k = 0;
    while (p < e && (a_alnum((unsigned char)*p) || *p == '-') && k + 1 < tag_len)
        tag[k++] = (char)a_lower((unsigned char)*p++);
    tag[k] = 0;
    *attrs = p;
    *attrs_len = (size_t)(e - p);
    return (size_t)(e - s) + 1;
}

static void walk(state_t* st, const char* s, size_t n) {
    out_t* o = &st->o;
    char skip_tag[16] = "";
    int skip_depth = 0;
    for (size_t i = 0; i < n;) {
        if (s[i] == '<') {
            if (i + 4 <= n && !memcmp(s + i, "<!--", 4)) {
                const char* e = strstr(s + i + 4, "-->");
                if (!e || e >= s + n)
                    break;
                i = (size_t)(e - s) + 3;
                continue;
            }
            char tag[16];
            bool closing;
            const char* attrs;
            size_t alen;
            const size_t len = scan_tag(s + i, n - i, tag, sizeof tag, &closing, &attrs, &alen);
            if (!len)
                break;
            i += len;
            if (!tag[0])
                continue; /* <!DOCTYPE>, <?xml ...?> */
            const bool self = alen && attrs[alen - 1] == '/';
            if (skip_depth) {
                if (!strcmp(tag, skip_tag) && !self && !is_void(tag))
                    skip_depth += closing ? -1 : 1;
                continue;
            }
            if (!closing && !self && !is_void(tag) && (skipped_tag(tag) || skipped_class(attrs, alen))) {
                memcpy(skip_tag, tag, sizeof skip_tag); /* both 16, tag terminated */
                skip_depth = 1;
                continue;
            }
            if (closing)
                close_tag(st, tag);
            else
                open_tag(st, tag);
        }
        else if (skip_depth) {
            i++;
        }
        else if (s[i] == '&') {
            const size_t len = entity(o, s + i, n - i);
            if (len)
                i += len;
            else
                put(o, s + i++, 1);
        }
        else if (a_space((unsigned char)s[i])) {
            space(o);
            i++;
        }
        else {
            size_t j = i;
            while (j < n && s[j] != '<' && s[j] != '&' && !a_space((unsigned char)s[j]))
                j++;
            put(o, s + i, j - i);
            i = j;
        }
    }
}

static const char* find(const char* s, size_t n, const char* needle) {
    const size_t l = strlen(needle);
    for (size_t i = 0; i + l <= n; i++)
        if (s[i] == needle[0] && !memcmp(s + i, needle, l))
            return s + i;
    return NULL;
}

char* zim_html_text(const char* html, size_t len) {
    state_t st;
    memset(&st, 0, sizeof st);

    /* The article: from the parser output's tag (or the body) to the
     * category links (or the end). */
    const char* start = find(html, len, "mw-parser-output");
    if (!start)
        start = find(html, len, "<body");
    if (start) {
        const char* gt = memchr(start, '>', len - (size_t)(start - html));
        start = gt ? gt + 1 : html;
    }
    else {
        start = html;
    }
    const size_t rest = len - (size_t)(start - html);
    const char* end = find(start, rest, "id=\"catlinks\"");
    if (!end)
        end = find(start, rest, "class=\"zim-footer\"");
    if (end) {
        while (end > start && *end != '<')
            end--;
    }
    else {
        end = html + len;
    }
    walk(&st, start, (size_t)(end - start));

    /* The licence line: CC BY-SA asks for it with the text. */
    const char* foot = find(html, len, "class=\"zim-footer\"");
    if (foot) {
        const char* gt = memchr(foot, '>', len - (size_t)(foot - html));
        const char* close = gt ? find(gt, len - (size_t)(gt - html), "</div>") : NULL;
        if (gt && close) {
            blank_line(&st.o);
            walk(&st, gt + 1, (size_t)(close - gt - 1));
        }
    }

    out_t* o = &st.o;
    if (o->oom) {
        free(o->s);
        return NULL;
    }
    if (!o->s)
        put(o, "", 0);
    /* No space at a line's end, no more than one blank line, none at the
     * start or end. (A line's own indent, a list's or a dd's, stays.) */
    size_t w = 0, line = 0;
    int newlines = 2;
    for (size_t r = 0; r < o->n; r++) {
        const char c = o->s[r];
        if (c == '\n') {
            while (w > line && o->s[w - 1] == ' ')
                w--;
            /* A list item left empty (its audio table skipped): no line. */
            size_t k = line;
            while (k < w && o->s[k] == ' ')
                k++;
            if (k + 1 == w && o->s[k] == '-') {
                w = line;
                newlines = line ? 1 : 2;
                continue;
            }
            line = w + 1;
            if (++newlines <= 2)
                o->s[w++] = c;
            else
                line = w;
        }
        else {
            newlines = 0;
            o->s[w++] = c;
        }
    }
    while (w && (o->s[w - 1] == '\n' || o->s[w - 1] == ' '))
        w--;
    o->s[w] = 0;
    return o->s;
}
