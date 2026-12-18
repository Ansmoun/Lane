#ifndef LANE_POLKIT_AGENT_H
#define LANE_POLKIT_AGENT_H

#include <stdint.h>

#include "lane/dbus.h"
#include "lane/server.h"

/* lane/polkit_agent — agente de autenticación PolicyKit1 (B2).
 *
 * Proceso propio supervisado por laned. Registra el agente en la
 * autoridad por D-Bus (marshal anidado de lane/dbus), muestra un
 * diálogo de password sobre LaneTK-C (lane_prompt) al recibir
 * BeginAuthentication y responde con AuthenticationAgentResponse2.
 * La verificación de credenciales es un callback inyectable (PAM o
 * backend propio viven fuera; en pruebas, backend falso).
 */

typedef struct lane_polkit_agent lane_polkit_agent;

/* Devuelve 1 si la contraseña es válida para la acción. */
typedef int (*lane_polkit_verify_fn)(const char *action_id,
                                     const char *message,
                                     const char *login,
                                     const char *password, void *ud);

/* s: server LaneTK para el diálogo. bus_address NULL → sesión.
 * authority: destino del servicio (NULL → el estándar). */
lane_polkit_agent *lane_polkit_agent_open(lane_server *s,
                                          const char *bus_address,
                                          const char *authority,
                                          lane_polkit_verify_fn verify,
                                          void *ud);
void lane_polkit_agent_free(lane_polkit_agent *a);

/* Procesa mensajes entrantes (BeginAuthentication/CancelAuthentication)
 * y contesta. Bloquea hasta timeout_ms. Devuelve 1 si hay diálogo
 * visible al salir, 0 si no, -1 en error de conexión. */
int lane_polkit_agent_poll(lane_polkit_agent *a, int timeout_ms);

int lane_polkit_agent_fd(const lane_polkit_agent *a);
/* 1 = diálogo de autenticación visible. */
int lane_polkit_agent_busy(const lane_polkit_agent *a);

/* Inyecta una tecla en el diálogo visible (automatización y teclado
 * propio del agente). */
void lane_polkit_agent_key(lane_polkit_agent *a, uint32_t keysym,
                           const char *text);

#endif
