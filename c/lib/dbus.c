/* lane/dbus — cliente D-Bus mínimo a mano (sin libdbus ni libsystemd).
 *
 * Wire protocol: little-endian, tipos y/b/i/u/s/o/g/v/arrays/structs.
 * Campos de cabecera: (yv) sin byte de tipo, structs alineados a 8 desde
 * el inicio del mensaje; el array de campos empieza en el offset 24.
 */

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "lane/dbus.h"

#define HDR_FIXED 16

struct lane_dbus {
    int fd;
    uint32_t serial;
    char unique[64];
    unsigned char *rbuf;
    size_t rlen, rcap;
};

/* ---------- buffer de escritura ---------- */

typedef struct {
    unsigned char *p;
    size_t len, cap;
    int fail;
} wbuf;

static void wneed(wbuf *w, size_t n)
{
    if (w->fail || w->len + n <= w->cap) return;
    size_t cap = w->cap ? w->cap : 256;
    while (cap < w->len + n) cap *= 2;
    unsigned char *np = realloc(w->p, cap);
    if (!np) { w->fail = 1; return; }
    w->p = np;
    w->cap = cap;
}

static void wput(wbuf *w, const void *data, size_t n)
{
    if (n == 0) return;
    wneed(w, n);
    if (w->fail) return;
    memcpy(w->p + w->len, data, n);
    w->len += n;
}

static void walign(wbuf *w, size_t a)
{
    static const unsigned char z[8] = {0};
    size_t pad = (a - (w->len % a)) % a;
    wput(w, z, pad);
}

static void wu8(wbuf *w, unsigned char v) { wput(w, &v, 1); }

static void wu32(wbuf *w, uint32_t v)
{
    unsigned char b[4] = { (unsigned char)v, (unsigned char)(v >> 8),
                           (unsigned char)(v >> 16), (unsigned char)(v >> 24) };
    wput(w, b, 4);
}

static void wstring(wbuf *w, const char *s)
{
    size_t n = s ? strlen(s) : 0;
    walign(w, 4);
    wu32(w, (uint32_t)n);
    wput(w, s ? s : "", n + 1);
}

static void wsig(wbuf *w, const char *s)
{
    size_t n = strlen(s);
    wu8(w, (unsigned char)n);
    wput(w, s, n + 1);
}

/* ---------- firmas ---------- */

static size_t sig_align(char c)
{
    switch (c) {
    case 'y': case 'g': case 'v': return 1;
    case 'b': case 'i': case 'u': case 's': case 'o': return 4;
    default: return 8;
    }
}

/* avanza una firma completa (contenedores incluidos) */
static const char *sig_skip(const char *s)
{
    switch (*s) {
    case 'a': return sig_skip(s + 1);
    case '(': case '{': {
        int dp = 0, db = 0;
        do {
            if (*s == '(') dp++;
            else if (*s == ')') dp--;
            else if (*s == '{') db++;
            else if (*s == '}') db--;
            if (dp == 0 && db == 0) return s + 1;
            s++;
        } while (*s);
        return s;
    }
    case 0: return s;
    default: return s + 1;
    }
}

/* ---------- lectura ---------- */

static int rd_need(lane_dbus *d, size_t n, int timeout_ms)
{
    while (d->rlen < n) {
        if (d->rlen == d->rcap) {
            size_t cap = d->rcap * 2;
            unsigned char *np = realloc(d->rbuf, cap);
            if (!np) return -1;
            d->rbuf = np;
            d->rcap = cap;
        }
        struct pollfd pf = { .fd = d->fd, .events = POLLIN };
        int pr = poll(&pf, 1, timeout_ms);
        if (pr <= 0) return pr == 0 ? -2 : -1;
        ssize_t r = read(d->fd, d->rbuf + d->rlen, d->rcap - d->rlen);
        if (r <= 0) return -1;
        d->rlen += (size_t)r;
    }
    return 0;
}

static void rd_consume(lane_dbus *d, size_t n)
{
    if (n > d->rlen) n = d->rlen;
    memmove(d->rbuf, d->rbuf + n, d->rlen - n);
    d->rlen -= n;
}

static uint32_t rd_u32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Tamaño total del mensaje a partir de la cabecera fija (ya leída). */
static size_t msg_total(const unsigned char *p)
{
    uint32_t body_len = rd_u32(p + 4);
    uint32_t flen = rd_u32(p + 12);
    size_t h = (16u + flen + 7u) & ~(size_t)7u;
    return h + body_len;
}

/* Lee un valor con firma *sig (avanza la firma). Devuelve NULL en error.
 * out: captura el valor (escalar o string); sbuf: destino del string. */
static const unsigned char *rd_value(const unsigned char *p,
                                     const unsigned char *end,
                                     const char **sig, lane_dbus_value *out,
                                     char *sbuf, size_t sbufn)
{
    char c = **sig;
    if (!c) return NULL;
    (*sig)++;
    switch (c) {
    case 'y':
        if (end - p < 1) return NULL;
        if (out) { out->kind = LDB_UINT32; out->v.u = p[0]; }
        return p + 1;
    case 'b':
    case 'i':
    case 'u':
        p = (const unsigned char *)((uintptr_t)(p + 3) & ~(uintptr_t)3);
        if (end - p < 4) return NULL;
        if (out) {
            uint32_t v = rd_u32(p);
            if (c == 'b') { out->kind = LDB_BOOL; out->v.b = v != 0; }
            else if (c == 'i') { out->kind = LDB_INT32; out->v.i = (int32_t)v; }
            else { out->kind = LDB_UINT32; out->v.u = v; }
        }
        return p + 4;
    case 's':
    case 'o':
        p = (const unsigned char *)((uintptr_t)(p + 3) & ~(uintptr_t)3);
        if (end - p < 4) return NULL;
        {
            uint32_t n = rd_u32(p);
            p += 4;
            if (n > 0x2000000u || end - p < (ptrdiff_t)n + 1) return NULL;
            if (out) {
                out->kind = LDB_STRING;
                if (sbuf && sbufn > 0) {
                    size_t cn = n < sbufn - 1 ? n : sbufn - 1;
                    memcpy(sbuf, p, cn);
                    sbuf[cn] = 0;
                    out->v.s = sbuf;
                } else {
                    out->v.s = (const char *)p;
                }
            }
            return p + n + 1;
        }
    case 'g':
        if (end - p < 1) return NULL;
        {
            uint32_t n = p[0];
            p += 1;
            if (end - p < (ptrdiff_t)n + 1) return NULL;
            if (out) { out->kind = LDB_STRING; out->v.s = (const char *)p; }
            return p + n + 1;
        }
    case 'v':
        if (end - p < 1) return NULL;
        {
            uint32_t n = p[0];
            p += 1;
            if (n >= 64 || end - p < (ptrdiff_t)n + 1) return NULL;
            char vs[64];
            memcpy(vs, p, n);
            vs[n] = 0;
            p += n + 1;
            const char *inner = vs;
            return rd_value(p, end, &inner, out, sbuf, sbufn);
        }
    case 'a': {
        size_t ea = sig_align(**sig);
        p = (const unsigned char *)((uintptr_t)(p + 3) & ~(uintptr_t)3);
        if (end - p < 4) return NULL;
        uint32_t n = rd_u32(p);
        p += 4;
        p = (const unsigned char *)((uintptr_t)(p + ea - 1) & ~(uintptr_t)(ea - 1));
        if (end - p < (ptrdiff_t)n) return NULL;
        const unsigned char *ae = p + n;
        while (p < ae) {
            const char *e2 = *sig;
            p = rd_value(p, ae, &e2, NULL, NULL, 0);
            if (!p) return NULL;
        }
        *sig = sig_skip(*sig);
        return ae;
    }
    case '(':
    case '{': {
        p = (const unsigned char *)((uintptr_t)(p + 7) & ~(uintptr_t)7);
        const char *inner = *sig;
        const char *it = inner;
        int dp = 1, db = 0;
        while (*it) {
            if (*it == '(') dp++;
            else if (*it == ')') dp--;
            else if (*it == '{') db++;
            else if (*it == '}') db--;
            if (dp == 0 && db == 0) break;
            it++;
        }
        size_t ilen = (size_t)(it - inner);
        if (ilen >= 64) return NULL;
        char slice[64];
        memcpy(slice, inner, ilen);
        slice[ilen] = 0;
        const char *fs = slice;
        while (*fs && p && p < end) {
            const char *e2 = fs;
            p = rd_value(p, end, &e2, NULL, NULL, 0);
            if (!p) return NULL;
            fs = e2;
        }
        if (*it) it++;
        *sig = it;
        return p;
    }
    default:
        return NULL;
    }
}

/* Campos de cabecera: 1=path 2=iface 3=member 4=error_name 5=reply_serial
 * 6=dest 7=sender 8=sig */
static int parse_msg(lane_dbus *d, lane_dbus_msg *out)
{
    memset(out, 0, sizeof *out);
    const unsigned char *p = d->rbuf;
    if (p[0] != 'l') return -1;
    out->type = p[1];
    out->serial = rd_u32(p + 8);
    uint32_t body_len = rd_u32(p + 4);
    uint32_t flen = rd_u32(p + 12);
    if (flen > 0x1000000u || body_len > 0x8000000u) return -1;

    const unsigned char *fe = d->rbuf + 16 + flen;
    const unsigned char *body = d->rbuf + (((16u + flen) + 7u) & ~(size_t)7u);
    const unsigned char *body_end = body + body_len;

    char sigbuf[64];
    char hscratch[256];
    static char sb[8][160];
    const unsigned char *f = d->rbuf + 16;
    while (f < fe) {
        f = (const unsigned char *)((uintptr_t)(f + 7) & ~(uintptr_t)7);
        if (f >= fe) break;
        if (fe - f < 2) return -1;
        unsigned char code = f[0];
        uint32_t sl = f[1];
        f += 2;
        if (sl >= 8 || fe - f < (ptrdiff_t)sl + 1) return -1;
        char vs[8];
        memcpy(vs, f, sl);
        vs[sl] = 0;
        f += sl + 1;
        lane_dbus_value v = {0};
        char *dst = NULL;
        size_t dn = 0;
        char s2[8];
        snprintf(s2, sizeof s2, "%s", vs);
        const char *sigp = s2;
        f = rd_value(f, fe, &sigp, &v, hscratch, sizeof hscratch);
        if (!f) return -1;
        switch (code) {
        case 1: dst = out->path; dn = sizeof out->path; break;
        case 2: dst = out->iface; dn = sizeof out->iface; break;
        case 3: dst = out->member; dn = sizeof out->member; break;
        case 4: dst = out->error_name; dn = sizeof out->error_name; break;
        case 5: out->reply_serial = v.v.u; break;
        case 7: dst = out->sender; dn = sizeof out->sender; break;
        case 8:
            snprintf(sigbuf, sizeof sigbuf, "%.63s", v.v.s ? v.v.s : "");
            snprintf(out->sig, sizeof out->sig, "%.31s", sigbuf);
            break;
        default: break;
        }
        if (dst && v.kind == LDB_STRING && v.v.s)
            snprintf(dst, dn, "%s", v.v.s);
    }

    const char *sig = sigbuf;
    while (*sig && body < body_end && out->nargs < 8) {
        lane_dbus_value v = {0};
        char *dst = sb[out->nargs];
        size_t dn = sizeof sb[out->nargs];
        const char *onep = sig;
        const unsigned char *np = rd_value(body, body_end, &onep, &v, dst, dn);
        if (!np) break;
        out->args[out->nargs++] = v;
        body = np;
        sig = onep;
    }
    return 0;
}

/* ---------- conexión ---------- */

static int hex_auth(char *out, size_t n)
{
    unsigned uid = (unsigned)getuid();
    char dec[16];
    snprintf(dec, sizeof dec, "%u", uid);
    static const char hx[] = "0123456789abcdef";
    size_t o = 0;
    for (const char *s = dec; *s && o + 2 < n; s++) {
        out[o++] = hx[(*s >> 4) & 0xf];
        out[o++] = hx[*s & 0xf];
    }
    out[o] = 0;
    return (int)o;
}

static int sock_connect(const char *address)
{
    char addr[512];
    snprintf(addr, sizeof addr, "%s", address ? address : "");
    char *save = NULL;
    for (char *cand = strtok_r(addr, ";", &save); cand;
         cand = strtok_r(NULL, ";", &save)) {
        const char *path = NULL;
        int abstract = 0;
        if (!strncmp(cand, "unix:path=", 10)) {
            path = cand + 10;
        } else if (!strncmp(cand, "unix:abstract=", 14)) {
            path = cand + 14;
            abstract = 1;
        } else {
            continue;
        }
        int fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd < 0) return -1;
        struct sockaddr_un sa;
        memset(&sa, 0, sizeof sa);
        sa.sun_family = AF_UNIX;
        size_t n = strlen(path);
        if (abstract) {
            if (n >= sizeof sa.sun_path - 1) { close(fd); continue; }
            sa.sun_path[0] = 0;
            memcpy(sa.sun_path + 1, path, n);
            n += 1;
        } else {
            if (n >= sizeof sa.sun_path) { close(fd); continue; }
            memcpy(sa.sun_path, path, n + 1);
        }
        socklen_t sl = (socklen_t)(sizeof sa.sun_family + n);
        if (connect(fd, (struct sockaddr *)&sa, sl) == 0) return fd;
        close(fd);
    }
    return -1;
}

lane_dbus *lane_dbus_connect(const char *address)
{
    if (!address) address = getenv("DBUS_SESSION_BUS_ADDRESS");
    if (!address) address = "unix:path=/run/dbus/system_bus_socket";
    int fd = sock_connect(address);
    if (fd < 0) return NULL;

    char hx[8];
    hex_auth(hx, sizeof hx);
    char auth[64];
    auth[0] = 0;
    int al = 1 + snprintf(auth + 1, sizeof auth - 1, "AUTH EXTERNAL %s\r\n",
                          hx);
    if (write(fd, auth, (size_t)al) < 0) { close(fd); return NULL; }
    char resp[64] = {0};
    size_t got = 0;
    while (got < sizeof resp - 1) {
        ssize_t r = read(fd, resp + got, 1);
        if (r <= 0) { close(fd); return NULL; }
        if (resp[got] == '\n') break;
        got++;
    }
    if (strncmp(resp, "OK", 2) != 0) { close(fd); return NULL; }
    if (write(fd, "BEGIN\r\n", 7) < 0) { close(fd); return NULL; }

    lane_dbus *d = calloc(1, sizeof *d);
    if (!d) { close(fd); return NULL; }
    d->fd = fd;
    d->serial = 1;
    d->rcap = 4096;
    d->rbuf = malloc(d->rcap);
    if (!d->rbuf) { free(d); close(fd); return NULL; }

    lane_dbus_msg rep;
    if (lane_dbus_call(d, "org.freedesktop.DBus", "/org/freedesktop/DBus",
                       "org.freedesktop.DBus", "Hello", "", NULL, &rep,
                       5000) != 0 || rep.nargs < 1 ||
        rep.args[0].kind != LDB_STRING) {
        lane_dbus_free(d);
        return NULL;
    }
    snprintf(d->unique, sizeof d->unique, "%s", rep.args[0].v.s);
    return d;
}

void lane_dbus_free(lane_dbus *d)
{
    if (!d) return;
    close(d->fd);
    free(d->rbuf);
    free(d);
}

int lane_dbus_fd(lane_dbus *d) { return d ? d->fd : -1; }

uint32_t lane_dbus_serial(const lane_dbus *d) { return d ? d->serial : 0; }

/* ---------- escritura de mensajes ---------- */

static void marshal_value(wbuf *w, const char *sig,
                          const lane_dbus_value *v)
{
    if (w->fail) return;
    char c = sig[0];
    switch (c) {
    case 'y':
        wu8(w, (unsigned char)(v && v->kind == LDB_UINT32 ? v->v.u : 0));
        break;
    case 'b':
        walign(w, 4);
        wu32(w, v && v->kind == LDB_BOOL ? (v->v.b ? 1u : 0u) : 0u);
        break;
    case 'i':
        walign(w, 4);
        wu32(w, v ? (uint32_t)v->v.i : 0u);
        break;
    case 'u':
        walign(w, 4);
        wu32(w, v ? v->v.u : 0u);
        break;
    case 's':
    case 'o':
        wstring(w, v && v->kind == LDB_STRING ? v->v.s : "");
        break;
    case 'v': {
        const char *inner = v && v->kind == LDB_VARIANT &&
                                    v->v.c.sig && v->v.c.items
                                ? v->v.c.sig
                                : "s";
        wsig(w, inner);
        marshal_value(w, inner,
                      v && v->kind == LDB_VARIANT ? v->v.c.items : NULL);
        break;
    }
    case 'a': {
        const char *es = sig + 1;
        walign(w, 4);
        size_t off = w->len;
        wu32(w, 0);
        walign(w, sig_align(es[0]));
        size_t start = w->len;
        int n = v && v->kind == LDB_ARRAY && v->v.c.items ? v->v.c.n : 0;
        for (int i = 0; i < n; i++)
            marshal_value(w, es, &v->v.c.items[i]);
        if (!w->fail && w->p) {
            uint32_t nbytes = (uint32_t)(w->len - start);
            w->p[off] = (unsigned char)nbytes;
            w->p[off + 1] = (unsigned char)(nbytes >> 8);
            w->p[off + 2] = (unsigned char)(nbytes >> 16);
            w->p[off + 3] = (unsigned char)(nbytes >> 24);
        }
        break;
    }
    case '(': case '{': {
        char close = c == '(' ? ')' : '}';
        walign(w, 8);
        const char *p = sig + 1;
        int n = v && v->kind == LDB_STRUCT && v->v.c.items ? v->v.c.n : 0;
        for (int i = 0; i < n && *p && *p != close; i++) {
            marshal_value(w, p, &v->v.c.items[i]);
            p = sig_skip(p);
        }
        break;
    }
    default:
        break;
    }
}

static void marshal_body(wbuf *w, const char *sig,
                         const lane_dbus_value *args, int nargs)
{
    const char *p = sig;
    for (int i = 0; i < nargs && p && *p; i++) {
        marshal_value(w, p, &args[i]);
        p = sig_skip(p);
    }
}

static void add_field(wbuf *fields, unsigned char code, const char *fsig,
                      const char *sval)
{
    walign(fields, 8);
    wu8(fields, code);
    wsig(fields, fsig);
    if (fsig[0] == 'g') wsig(fields, sval);
    else wstring(fields, sval);
}

int lane_dbus_call(lane_dbus *d, const char *dest, const char *path,
                   const char *iface, const char *member,
                   const char *sig, const lane_dbus_value *args,
                   lane_dbus_msg *reply, int timeout_ms)
{
    if (!d || !path || !iface || !member) return -1;
    wbuf w = {0};
    wu8(&w, 'l');
    wu8(&w, 1);
    wu8(&w, 0);
    wu8(&w, 1);
    uint32_t serial = ++d->serial;
    wu32(&w, 0);
    wu32(&w, serial);

    wbuf fields = {0};
    add_field(&fields, 1, "o", path);
    add_field(&fields, 2, "s", iface);
    add_field(&fields, 3, "s", member);
    if (dest) add_field(&fields, 6, "s", dest);
    if (sig && *sig) add_field(&fields, 8, "g", sig);

    wu32(&w, (uint32_t)fields.len);
    walign(&w, 8);
    wput(&w, fields.p, fields.len);
    free(fields.p);

    walign(&w, 8);
    size_t body_off = w.len;
    int nargs = 0;
    if (sig) while (sig[nargs]) nargs++;
    if (nargs > 8) nargs = 8;
    if (args && nargs) {
        wbuf body = {0};
        marshal_body(&body, sig, args, nargs);
        wput(&w, body.p, body.len);
        free(body.p);
    }

    uint32_t body_len = (uint32_t)(w.len - body_off);
    w.p[4] = (unsigned char)body_len;
    w.p[5] = (unsigned char)(body_len >> 8);
    w.p[6] = (unsigned char)(body_len >> 16);
    w.p[7] = (unsigned char)(body_len >> 24);

    if (w.fail) { free(w.p); return -1; }
    size_t off = 0;
    while (off < w.len) {
        ssize_t r = write(d->fd, w.p + off, w.len - off);
        if (r <= 0) {
            if (r < 0 && errno == EINTR) continue;
            free(w.p);
            return -1;
        }
        off += (size_t)r;
    }
    free(w.p);

    for (;;) {
        if (d->rlen < HDR_FIXED) {
            int r = rd_need(d, HDR_FIXED, timeout_ms);
            if (r != 0) return -1;
        }
        size_t total = msg_total(d->rbuf);
        int r = rd_need(d, total, timeout_ms);
        if (r != 0) return -1;
        lane_dbus_msg m;
        if (parse_msg(d, &m) != 0) return -1;
        rd_consume(d, total);
        if ((m.type == 3 || m.type == 5) && m.reply_serial == serial) {
            if (reply) *reply = m;
            return 0;
        }
    }
}

int lane_dbus_add_match(lane_dbus *d, const char *rule, int timeout_ms)
{
    lane_dbus_value v = { .kind = LDB_STRING, .v.s = rule };
    return lane_dbus_call(d, "org.freedesktop.DBus", "/org/freedesktop/DBus",
                          "org.freedesktop.DBus", "AddMatch", "s", &v, NULL,
                          timeout_ms);
}

int lane_dbus_next_msg(lane_dbus *d, lane_dbus_msg *out, int timeout_ms)
{
    if (!d) return -1;
    for (;;) {
        if (d->rlen >= HDR_FIXED) {
            size_t total = msg_total(d->rbuf);
            if (d->rlen >= total) {
                if (parse_msg(d, out) != 0) return -1;
                rd_consume(d, total);
                return 1;
            }
        }
        int r = rd_need(d, d->rlen + 1, timeout_ms);
        if (r == -2) return 0;
        if (r != 0) return -1;
    }
}

/* ---------- respuesta a method calls ---------- */

int lane_dbus_reply(lane_dbus *d, const lane_dbus_msg *m, const char *errname,
                    const char *sig, const lane_dbus_value *args)
{
    if (!d || !m || !m->serial) return -1;
    wbuf w = {0};
    wu8(&w, 'l');
    wu8(&w, errname ? 5 : 3);
    wu8(&w, 0);
    wu8(&w, 1);
    uint32_t serial = ++d->serial;
    wu32(&w, 0);
    wu32(&w, serial);

    wbuf fields = {0};
    walign(&fields, 8);
    wu8(&fields, 5);
    wsig(&fields, "u");
    walign(&fields, 4);
    wu32(&fields, m->serial);
    if (m->sender[0]) {
        walign(&fields, 8);
        wu8(&fields, 6);
        wsig(&fields, "s");
        wstring(&fields, m->sender);
    }
    if (errname) {
        walign(&fields, 8);
        wu8(&fields, 4);
        wsig(&fields, "s");
        wstring(&fields, errname);
    }
    if (sig && *sig) {
        walign(&fields, 8);
        wu8(&fields, 8);
        wsig(&fields, "g");
        wsig(&fields, sig);
    }

    wu32(&w, (uint32_t)fields.len);
    walign(&w, 8);
    wput(&w, fields.p, fields.len);
    free(fields.p);

    walign(&w, 8);
    size_t body_off = w.len;
    if (args && sig && *sig) {
        wbuf body = {0};
        int nargs = 0;
        const char *p = sig;
        while (*p) {
            nargs++;
            p = sig_skip(p);
        }
        marshal_body(&body, sig, args, nargs);
        wput(&w, body.p, body.len);
        free(body.p);
    }
    uint32_t body_len = (uint32_t)(w.len - body_off);
    w.p[4] = (unsigned char)body_len;
    w.p[5] = (unsigned char)(body_len >> 8);
    w.p[6] = (unsigned char)(body_len >> 16);
    w.p[7] = (unsigned char)(body_len >> 24);

    if (w.fail) { free(w.p); return -1; }
    size_t off = 0;
    while (off < w.len) {
        ssize_t r = write(d->fd, w.p + off, w.len - off);
        if (r <= 0) {
            if (r < 0 && errno == EINTR) continue;
            free(w.p);
            return -1;
        }
        off += (size_t)r;
    }
    free(w.p);
    return 0;
}

/* ---------- constructores de valores ---------- */

lane_dbus_value lane_dbus_v_variant(const char *sig,
                                    const lane_dbus_value *inner)
{
    lane_dbus_value v = { .kind = LDB_VARIANT };
    v.v.c.sig = sig;
    v.v.c.items = inner;
    v.v.c.n = 1;
    return v;
}

lane_dbus_value lane_dbus_v_array(const char *elem_sig,
                                  const lane_dbus_value *items, int n)
{
    lane_dbus_value v = { .kind = LDB_ARRAY };
    v.v.c.sig = elem_sig;
    v.v.c.items = items;
    v.v.c.n = n;
    return v;
}

lane_dbus_value lane_dbus_v_struct(const char *sig,
                                   const lane_dbus_value *items, int n)
{
    lane_dbus_value v = { .kind = LDB_STRUCT };
    v.v.c.sig = sig;
    v.v.c.items = items;
    v.v.c.n = n;
    return v;
}

lane_dbus_value lane_dbus_v_u32(uint32_t u)
{
    lane_dbus_value v = { .kind = LDB_UINT32 };
    v.v.u = u;
    return v;
}

lane_dbus_value lane_dbus_v_string(const char *s)
{
    lane_dbus_value v = { .kind = LDB_STRING };
    v.v.s = s;
    return v;
}
