#ifndef LANE_DBUS_H
#define LANE_DBUS_H

#include <stdint.h>

/* lane/dbus — cliente D-Bus mínimo a mano (sin libdbus ni libsystemd).
 *
 * Suficiente para elogind/login1 (llamadas y señales) y para Hello.
 * El wire protocol soporta en lectura: y b i u s o g y contenedores
 * (a, v, r, {..}) de esos tipos; en escritura: b i u s o.
 */

typedef enum {
    LDB_NONE = 0,
    LDB_BOOL,
    LDB_INT32,
    LDB_UINT32,
    LDB_STRING,
    /* compuestos (marshal y, en lectura, también sirven para marcar el
     * slot aunque el contenido se descarte): sig apunta a la firma del
     * elemento (a), completa con paréntesis ( y {, o interna (v). */
    LDB_VARIANT,
    LDB_ARRAY,
    LDB_STRUCT,
} lane_dbus_kind;

typedef struct lane_dbus_value lane_dbus_value;

struct lane_dbus_value {
    lane_dbus_kind kind;
    union {
        int b;
        int32_t i;
        uint32_t u;
        const char *s;
        struct {
            const char *sig;
            const lane_dbus_value *items;
            int n;
        } c;
    } v;
};

/* Mensaje recibido (señal o respuesta con sus argumentos). Los strings
 * apuntan a memoria interna del mensaje, válida hasta el siguiente
 * lane_dbus_next_msg del mismo cliente. */
typedef struct {
    int type;               /* 3 = method_return, 4 = signal, 5 = error */
    uint32_t serial;
    uint32_t reply_serial;
    char iface[96];
    char member[96];
    char path[160];
    char sender[96];
    char sig[32];
    lane_dbus_value args[8];
    int nargs;
    char error_name[96];
} lane_dbus_msg;

typedef struct lane_dbus lane_dbus;

/* Conecta y autentica. address == NULL → DBUS_SESSION_BUS_ADDRESS.
 * Devuelve NULL si falla la conexión o el auth/Hello. */
lane_dbus *lane_dbus_connect(const char *address);
void lane_dbus_free(lane_dbus *d);

int lane_dbus_fd(lane_dbus *d);

/* Llamada síncrona. args/sig: sig es la firma de los args ("", "s", "su"...).
 * reply puede ser NULL (descarta). Devuelve 0 OK, -1 error
 * (lane_dbus_msg.type==5 en reply si el peer devolvió error). */
int lane_dbus_call(lane_dbus *d, const char *dest, const char *path,
                   const char *iface, const char *member,
                   const char *sig, const lane_dbus_value *args,
                   lane_dbus_msg *reply, int timeout_ms);

/* Se registra en el bus. Devuelve 0 OK. */
int lane_dbus_add_match(lane_dbus *d, const char *rule, int timeout_ms);

/* Lee el siguiente mensaje entrante (señal, reply ajeno o method call).
 * Bloquea hasta timeout_ms. Devuelve 1 mensaje, 0 timeout, -1 error. */
int lane_dbus_next_msg(lane_dbus *d, lane_dbus_msg *out, int timeout_ms);

/* Responde a un method call recibido (method_return; error si errname).
 * sig/args: cuerpo de la respuesta (puede ser ""). Devuelve 0 OK. */
int lane_dbus_reply(lane_dbus *d, const lane_dbus_msg *m, const char *errname,
                    const char *sig, const lane_dbus_value *args);

/* Ayudantes para construir compuestos: variante, array de elems y
 * struct/dict-entry. Los arrays de dict-entry usan LDB_STRUCT con sig
 * "{...}" dentro de un LDB_ARRAY con sig "{...}". */
lane_dbus_value lane_dbus_v_variant(const char *sig,
                                    const lane_dbus_value *inner);
lane_dbus_value lane_dbus_v_array(const char *elem_sig,
                                  const lane_dbus_value *items, int n);
lane_dbus_value lane_dbus_v_struct(const char *sig,
                                   const lane_dbus_value *items, int n);
lane_dbus_value lane_dbus_v_u32(uint32_t u);
lane_dbus_value lane_dbus_v_string(const char *s);

/* Marcar el reply pendiente de serial como consumido: los mensajes leídos
 * por next_msg que no interesan ya se descartan dentro; esto queda para
 * simetría con el flujo de señales. */
uint32_t lane_dbus_serial(const lane_dbus *d);

#endif
