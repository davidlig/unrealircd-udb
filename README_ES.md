# UDB para UnrealIRCd 6

UDB (Unreal DataBase) es un módulo global para **UnrealIRCd 6** que mantiene una base distribuida de nicks, canales, políticas por IP, ajustes, opciones por servidor y sanciones, con persistencia atómica, reconciliación por snapshots y control explícito de autoridad.

**Versión actual del módulo:** `4.0.0-rc2` (candidata a release)
**Compatibilidad declarada:** UnrealIRCd `6.2.*`
**Módulo:** `third/udb`
**Licencia:** GPL v2 o posterior

La versión del módulo es independiente del protocolo **HEL 4** y de la generación
**4** del almacenamiento nativo. Consulta la [guía técnica](doc/udb_technical_es.md)
para conocer los requisitos de despliegue y la [guía de pruebas](tests/README.md)
para el alcance de la validación y las limitaciones pendientes.

## Qué gestiona

| Bloque | Contenido |
|---|---|
| `N` | Nicks: contraseña, acceso CIDR, vhost, operclass, modos, snomasks, SWHOIS, forbid/suspend |
| `C` | Canales: founder, modos, topic, access, forbid/suspend y opciones |
| `I` | IP/realhost: clones, excepciones `nolines`, host/vhost explícito |
| `S` | Ajustes globales: clones, flood, servicios, cifrado/sufijo y propagador |
| `L` | Opciones por servidor, actualmente `DEBUG` |
| `K` | G-Line, Z-Line, Shun, Q-Line y Spamfilter |

UDB **no es un NickServ/ChanServ de registro interactivo**. Normalmente una autoridad/Services modifica la base por el protocolo S2S `DB`; cada IRCd valida, persiste y aplica esos cambios. El bloque K usa un único schema de perfil canónico; el contrato exacto de G/Z/S/Q y Spamfilter F dinámico está documentado en la guía técnica.

## Características principales

- Seis bloques persistentes con validación de esquema estricta.
- Mutaciones copy-on-write: persistencia antes de publicar el nuevo estado runtime.
- Commit nativo sobre archivos estables; sin reescritura de bloques de texto.
- Durabilidad de seis raíces mediante WAL global y dos slots de checkpoint.
- Protocolo **HEL 4** obligatorio entre peers UDB, con capacidad **OCL** obligatoria.
- Reconciliación `INF → RES → BEGIN/PUT/END → ACK` con manifiestos canónicos de estado SHA-256, límites de staging y timeouts de inactividad/absoluto.
- Freshness autoritativo (Política A): el propagador seleccionado es la autoridad; los timestamps locales del sistema de archivos (`mtime`) nunca anulan el estado de la red ni deciden propiedad de registros.
- Autoridad/propagador seleccionada únicamente entre peers directamente enlazados.
- Failover ordenado mediante `S::propagator`.
- Estado `READY/BOOTSTRAPPING` separado de salud `OK/DEGRADED/STALE`.
- Fail-closed: un nodo NOT_READY rechaza nuevos clientes locales hasta recuperar una base durable.
- Registro distribuido de operclasses **OCL** y vista global consistente **OCLG**.
- Propagación multihop de mutaciones, manteniendo los snapshots de reconciliación hop-by-hop.

## Instalación

El repositorio distribuye un bundle único en:

```text
dist/udb.c
```

La metadata de `modules.list` declara `third/udb` para UnrealIRCd `6.2.*`. Tras instalar/compilar el módulo con el mecanismo de módulos de UnrealIRCd, la configuración debe cargarlo:

```text
loadmodule "third/udb";
```

Configuración mínima habitual cuando la base debe obtenerse de Services/otro peer:

```text
udb {
    propagator "ares-services.example.net";
};
```

Después valida y reinicia UnrealIRCd:

```bash
./unrealircd configtest
./unrealircd restart
```

Si no hay ninguna política de propagador, un directorio realmente nuevo se inicializa como autoridad **standalone** con una base vacía READY. Una vez READY y sin política, ese nodo no acepta imports remotos.

## Configuración

```text
udb {
    propagator "ares-services.example.net";
    password-flood "5:60";
    cache-size 134217728;
    max-staged-records 10000000;
    max-staged-bytes 17179869184;
    sync-inactivity-timeout 60;
    sync-absolute-timeout 3600;
    stale-timeout 300;
    anti-entropy-interval 1800;
};
```

| Directiva | Default | Observación |
|---|---:|---|
| `propagator` | — | Un único nombre de servidor en configuración local |
| `password-flood` | `5:60` | Intentos fallidos por perfil/IP y ventana temporal; cada intento de contraseña añade además 3 s de fake lag nativo |
| `cache-size` | 128 MiB | Bytes decimales; local |
| `max-staged-records` | 10,000,000 | Por bloque |
| `max-staged-bytes` | 16 GiB | Cuota física |
| `sync-inactivity-timeout` | 60 s | Se renueva con actividad PUT |
| `sync-absolute-timeout` | 3600 s | Absoluto |
| `stale-timeout` | 300 s | Tiempo NOT_READY antes de STALE |
| `anti-entropy-interval` | 1800 s | Cadencia de MANIFEST REQ con ±10% de jitter |

`S::propagator`, a diferencia de la directiva local, puede contener una lista ordenada:

```text
udb-a.example.net,udb-b.example.net,udb-c.example.net
```

La configuración local tiene precedencia sobre el valor distribuido de S.

## Persistencia

El almacén nuevo exclusivo está en **`PERMDATADIR/udb`**: seis contenedores binarios
estables `udb_N/C/I/S/L/K.db`, `udb_wal.db` y dos slots `udb_meta0/1.db`.
No hay migración ni lector compatible. Despliega el módulo nuevo en todos los nodos;
no edites archivos activos ni restaures sólo parte del almacén.

Las consultas indexadas leen páginas acotadas bajo demanda, no bloques completos.
La caché usa 128 MiB por defecto y se configura por nodo en bytes decimales,
por ejemplo `cache-size 268435456;` para 256 MiB. Más caché puede mejorar lecturas
calientes repetidas, no necesariamente cargas masivas. Las asignaciones auxiliares
de almacenamiento tienen un límite de 64 MiB, incluidos memtables y la cola total
de entregas/jobs de 8 MiB.

El flush de datos y del WAL global precede a publicación, efectos, ACK y relay.
El arranque recorre y valida los datos referenciados de las seis raíces antes de
servir: escala con los datos en CPU/I/O, pero no carga millones de filas en RAM.
La implementación Linux y las pruebas finales se ejecutan localmente; la rama
Windows nativa x64 NTFS/ACL/I/O aún requiere validación real MSVC/NTFS.

Las mediciones Linux de 1M/5M/10M con 128/256/512 MiB están en la
[validación técnica](doc/udb_technical_es.md#21-evidencia-de-validación-en-linux)
y el [informe estructurado](doc/native_storage_benchmarks.json). Miden el motor
de almacenamiento, no el rendimiento IRC ni un dispositivo con caché fría.

## Protocolo y sincronización

Un enlace directo negocia:

```text
DB <peer> HEL 4 <selector> <epoch> OCL [OCLG]
```

Sin HEL 4/OCL confirmado no se acepta el resto del protocolo; un timeout de HEL puede provocar que UDB aborte el enlace. HEL negocia capacidad y autoridad, pero no autentica criptográficamente al peer: UDB hereda la frontera de confianza del enlace de servidores de UnrealIRCd. Usa enlaces TLS autenticados y con verificación de certificado en cada salto UDB; sin TLS, snapshots, hashes de contraseña, claves de canal y mutaciones quedan expuestos en tránsito.

Los valores de propiedades DB siempre llevan etiquetas explícitas: `!n` es
NONE (no borrado), `!u5` es el entero 5 y `!sSGVsbG8gd29ybGQ=` es el texto
`Hello world` en Base64 canónico. Los números y las máscaras de bits usan decimal
canónico. Las rutas usan percent-encoding independiente; no existe un tipo BYTES
separado. Base64 conserva los bytes de cadena, pero no
los cifra; los esquemas rechazan contenidos inválidos, incluidos NUL/CR/LF.
HEL por sí solo no autoriza escrituras: deben permitirlas también el peer
seleccionado y el stream raíz adoptado de los seis bloques.

Para un stream raíz autorizado ya sincronizado (SID de ejemplo `9SV`, epoch
`0123456789abcdef`, watermark anterior 0), las primeras dos mutaciones podrían ser:

```text
:9SV DB * INS 0123456789abcdef 1 I::203.0.113.20::clones :!u5
:9SV DB * INS 0123456789abcdef 2 C::#chat::topic :!sSGVsbG8gd29ybGQ=
```

Usa el SID del servidor, no el UID de un usuario de servicios, y la siguiente
secuencia consecutiva del stream real. Consulta [todas las propiedades y ejemplos S2S para servicios IRC](doc/udb_technical_es.md#104-ejemplos-s2s-para-servicios-irc)
para requisitos, cada bloque, bits de opciones, borrados y snapshots iniciales PUT.

El bloque `K` usa `expires` como uint64 (`!u<timestamp_unix>` en protocolo) para sanciones temporales G/Z/S/Q/F; sin `expires` es permanente. Los followers retransmiten solicitudes `EXP` dirigidas salto a salto hacia la autoridad raíz seleccionada y nunca borran persistencia autoritativa localmente; sólo esa autoridad elimina el subtree vencido y origina el `DEL` secuenciado.


### Rutas IPv4/IPv6 del bloque K

En una ruta UDB, `::` es el separador de componentes, por lo que cada `:` de IPv6 es `%3A`; `@` y `/` imprimibles permanecen literales. Por ejemplo: `K::Z::2001%3Adb8%3A%3A1::reason`, `K::Z::2001%3Adb8%3A1234%3A%3A/48::reason`, `K::G::*@2001%3Adb8%3A%3A1::reason` y `K::S::*@2001%3Adb8%3A%3A1::reason`. Z exige la grafía canónica de dirección de `inet_ntop()` y la dirección de red CIDR (sin bits de host); G/S mantienen `user@host` y todavía no canonicalizan hosts IPv6. Consulta la guía técnica para ejemplos `DB INS`/`DEL` y la política completa.


INF vincula los seis digests/counts al mismo SID, epoch y watermark del origen. Los bloques divergentes usan staging de disco aislado BEGIN/PUT/END. END durable permite ACK, no READY; la promoción atómica y todo el replay/efectos retenido preceden a READY. Los valores usan `!n`, `!u<uint64>` o `!s<Base64>` explícitos. INF exige el SID/epoch del origen raíz y PUT/INS exigen valores tipados.

Las mutaciones en vivo son `INS`, `DEL` y `DRP`; `EXP` es una solicitud dirigida de expiración follower-a-autoridad. Las mutaciones conservan el SID/epoch/secuencia del origen raíz mientras cada relay las valida y retransmite; las transferencias staged siguen siendo salto a salto y nunca se reenvían.

Consulta [doc/udb_technical_es.md](doc/udb_technical_es.md) para la gramática completa y las invariantes de autoridad.

## Uso por usuarios

Sólo un perfil que contiene `N::pass` está protegido por contraseña y puede establecer identidad UDB:

```text
/NICK alice:Password
```

Si un nick protegido por contraseña está ocupado y se quiere recuperar:

```text
/NICK alice!Password
/GHOST alice Password
```

Sin `N::pass`, un perfil no es una identidad: el nick puede usarse si `forbid` y `access` lo permiten, pero no concede `account=<nick>`, `+r`, vhost, oper, modos, snomasks ni SWHOIS. Esos efectos configurados están dormidos: UDB no los aplica ni los utiliza como política negativa para retirar estado equivalente aportado por otra fuente, tampoco cuando se borra un registro dormido o un snapshot completo de N reemplaza o elimina el perfil. `N::access` restringe el uso del nick (y la autenticación cuando existe `pass`); coincidir con él nunca autentica. La sintaxis de contraseña/recovery no prueba propiedad en un perfil sin `pass`.

`N::snomasks` admite expresiones relativas (`+...`, `-...` o mixtas `+c-k`); las snomasks externas se preservan durante la reconciliación exclusiva del perfil. `N::oper` respeta estrictamente los opers externos: UDB nunca reemplaza ni asume la propiedad de una sesión oper preexistente, y la revocación sólo retira opers genuinamente concedidos por UDB sin alterar contadores de oper. Al revocar un oper propiedad de UDB se usa la limpieza nativa de deoper de UnrealIRCd, que elimina todas las snomasks, incluidas las modificadas externamente.

Una credencial `/NICK nick:Password` es de un solo uso y sólo aplica a ese intento: la cuenta, `+r` y los efectos del perfil sólo se materializan cuando el cambio de nick es efectivo, y un cambio rechazado (`433`, Q-line, límites de cambio de nick) deja intacta la identidad UDB activa del nick actual. Una autenticación explícita correcta envía `You are now identified for nickname <nick>.` como NOTICE de NickServ; los refresh internos del perfil no lo repiten. El registro inicial sigue la misma regla, y una credencial de un intento fallido nunca se reutiliza por un rename forzado posterior. Cuando un perfil antes passless recibe su primer `N::pass`, el `account`/`+r` de otra fuente no se acepta como su autenticación. Un cambio de nick forzado por servicios (`SVSNICK`) nunca es autenticación UDB: un nick protegido alcanzado sin una identidad activa válida se renombra de forma segura.

Un nick suspendido protegido por contraseña sigue exigiendo sus comprobaciones normales de `pass`/`access` antes de poder adoptarse. `N::pass` lleva `argon2id:$argon2id$…` o `crypt:` seguido de un hash que UnrealIRCd clasifica y verifica de forma nativa; `crypt:` sólo autentica bcrypt (`$2a$`/`$2b$`/`$2y$`) y `argon2id:` sólo Argon2id. Los hashes que dependen del `crypt()` del sistema, los valores en texto plano, las huellas de certificado y cualquier otro tipo detectado nunca autentican en ningún nodo. `sha256:` deja de estar soportado: un nodo con registros `sha256:` guardados se niega a abrir su almacenamiento y UnrealIRCd no arranca, así que mígralos antes de actualizar (consulta *Migración de contraseñas* en `doc/udb_technical_es.md`). Exige TLS a los clientes que envíen `/NICK nick:Password` o `/GHOST`, porque esos comandos transportan la contraseña proporcionada. La autenticación correcta queda ligada únicamente al nick activo: mientras exista `N::suspend`, UDB no publica account/`+r`, no aplica efectos del perfil y no conserva autenticación alguna. Al eliminar `suspend` de un perfil con `pass`, el ocupante actual se renombra y recibe los avisos de NickServ `The nickname <nick> is no longer suspended.` y después `You have been renamed. If you are the owner, please identify: /NICK <nick>:Password`; debe autenticarse de nuevo, mientras que un perfil sin `pass` no tiene identidad que revocar y mantiene a su ocupante. Account/`+r` por sí solos no pueden crear identidad. UDB no añade ni retira el `+S` de propiedad externa.

La clave de canal es exclusivamente el parámetro nativo `+k` de `C::<canal>::modes`, por ejemplo `+ntk secret`. Los `+i`, `+R`, `+z` y `+k` almacenados protegen tanto el primer JOIN como los posteriores. `C::<canal>::modes` rechaza el marcador de registro `r`, los rangos de miembro (`q`, `a`, `o`, `h`, `v`), `P` y `O`; la persistencia y la política sólo-oper se expresan únicamente con los bits `PERSISTENT` (`0x08`) y `OPER_ONLY` (`0x10`) de `C::options`. `LOCK_MODES` (`0x02`) permite los rangos de miembro y las listas `b/e/I`; `SECURE_OPS` (`0x20`) permite sólo a `+q` conceder rangos, y a los demás retirar rangos inferiores o el propio cuando lo permiten las reglas nativas. `SAMODE` conserva el acceso administrativo nativo. Los bits de opciones de canal se combinan en una máscara; el valor lógico `63` activa los seis (wire `!u63`). `OPER_ONLY` aplica el `+O` nativo cuando está disponible, pero el JOIN sigue fail-closed sin ese handler; suspend/unsuspend, la baja de options y el reemplazo del perfil lo reconcilian antes de `+P/-P`. Si se descarga el handler nativo, UDB borra su propiedad de `+O` y restaura el modo en los canales con `OPER_ONLY` activo cuando el handler vuelve; un `+O` independiente posterior sigue siendo independiente. Un operador IRC se salta todas las restricciones JOIN de UDB, incluidos `forbid`, `OPER_ONLY` y `+k`; un fundador identificado las elude salvo cuando el perfil tiene `suspend` o `forbid`, y al hacer JOIN conserva/recibe `+o` además del `+q` propiedad de UDB (mientras que a los primeros usuarios no fundadores se les retira el `+o` inicial). Las invitaciones no pueden eludir `forbid` ni `OPER_ONLY`, mientras que `/INVITE` y un `+I` materializado conservan el resto de su semántica nativa. El `+r` nativo es estado de canal registrado propiedad de UDB: se aplica al registrar el canal aunque ya exista, se retira mientras exista `C::<canal>::suspend` o se elimine el perfil, y se restaura junto con el `+q` del fundador al levantar la suspensión. Mientras existe `C::<canal>::suspend`, cada usuario local que entra al canal recibe un aviso de ChanServ con el valor almacenado como motivo de la suspensión.

Las restricciones JOIN nativas independientes siguen aplicándose a operadores IRC salvo que tengan el permiso de override correspondiente. Cualquier operador IRC puede entrar con un `+O` propiedad de UDB sin el permiso nativo `channel:operonly:join`; un `+O` independiente sigue exigiéndolo. UDB retira el `+O` nativo sólo cuando lo aplicó UDB; un `+O` independiente sobrevive a cambios de opciones no relacionados.

Un fundador identificado que ya está dentro de un canal registrado no suspendido puede recuperar su propio `+q` con `/MODE #canal +q nickname` sin rejoin, incluso con `LOCK_MODES` o `SECURE_OPS`. Esta excepción exige el nick actual del fundador, el modo de usuario `+r`, pertenencia al canal y un `+q` aislado con exactamente un destinatario que sea el propio emisor. No identifica al usuario ni amplía permisos para otros destinatarios, comandos de modos compuestos o `SAMODE`.

## Diagnóstico de operador

```text
/UDB STATUS
/UDB OPERCLASSES [filtro]
/UDB OPERCLASS <nombre>
/DBQ <block>[::path]
/DBQ <server> <block>[::path]
```

`/UDB STATUS` es la primera comprobación recomendada: muestra readiness, salud, recuperación, propagador seleccionado, política, disponibilidad y admisión de clientes.

`/UDB OPERCLASSES` verifica si todos los IRCd participantes han entregado inventario OCL. `/UDB OPERCLASS <nombre>` comprueba que una operclass exista y tenga el mismo digest efectivo en todos.

### Redacción de secretos

El código redacciona `N::*::pass`, `S::encryption_key` y el valor completo de `C::<canal>::modes`, ya que puede contener una clave nativa `+k`. Los avisos de debug de modos también redaccionan los parámetros cuando la expresión de modos contiene `k`.

## Desarrollo

Las fuentes canónicas viven en `src/`. No se debe editar `dist/udb.c` como fuente primaria.

Regenerar bundle:

```bash
scripts/format-sources.sh
python3 scripts/bundle.py
```

Comprobar drift sin modificar ficheros:

```bash
python3 scripts/bundle.py --check
```

CI compila UnrealIRCd Stable compatible y ejecuta pytest/cmocka y el motor nativo. Consulta la [guía de pruebas](tests/README.md) para la cobertura observada y los límites pendientes; una prueba Linux del motor no demuestra multihop ni Windows.

## Documentación

- [Documentación técnica en español](doc/udb_technical_es.md)
- [Technical documentation in English](doc/udb_technical_en.md)
- [README in English](README.md)

### Privacidad del host y vhosts personalizados

UDB usa el host derivado `.virtual` como cloak base (`+x`, sin `+t`), no como vhost retirable. Los hosts explícitos `N::vhost`, `I::host` y de oper son capas adicionales (`+xt`); `-t` vuelve a la base protegida. Un usuario local puede recuperar su `N::vhost` actual con `+t` sólo mientras esté autenticado por UDB, con `+r`, contraseña/acceso vigentes y sin suspend/forbid. Un `+r` externo no basta. Siguen aplicándose las restricciones nativas de cambio de host y los límites de flood. El usuario puede retirar voluntariamente su propio `+x` mediante `MODE` o `UMODE2`, mostrando su host real; `+x` recupera la base UDB conservada, no el cloak nativo ni el vhost N. La autorización nativa de UnrealIRCd controla los cambios de otros emisores, incluidos servicios; UDB no añade restricciones a `-x`. Actualizar la base (también durante una recarga) conserva el estado actual de `x`; materializar un vhost personalizado del perfil sigue activando `+xt`.

La desconexión nunca cambia la visibilidad elegida: los usuarios ocultos siguen ocultos y el `-x` voluntario sigue siendo una exposición explícita. Realhost/IP siguen disponibles internamente para matching y diagnósticos autorizados. Si desaparece la clave/sufijo de derivación, los usuarios existentes conservan su base protegida; los nuevos usan un cloak nativo validado o se rechazan si no existe uno seguro. Los hosts base se sincronizan como ModData temprano de cliente, propiedad de su servidor de origen, sin claves ni cambios al protocolo DB.

UDB puede recargarse, pero no descargarse en caliente. Actualiza todos los IRCd participantes. Al sustituir el módulo instalado, es preferible un reinicio controlado. Estas protecciones afectan al host público mostrado a usuarios normales, no al transporte entre servidores de confianza ni a diagnósticos autorizados de realhost/IP.
