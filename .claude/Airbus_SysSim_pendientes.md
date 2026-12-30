# Airbus SysSim: correcciones, features y pendientes

Repositorio: https://github.com/SantiQ0905/Airbus_SysSim
Versión revisada: v1.1, commit `236463d` (30 dic 2025)
Fecha de esta revisión: 30 dic 2026

## Cómo leer este documento

Los números de línea corresponden al commit `236463d`. Al aplicar el parche se recorren un poco.

| Marca | Qué significa |
|---|---|
| **En el parche** | La corrección ya está escrita en `syssim-correcciones.patch`. Compila y la probé con el núcleo |
| **Comprobado** | El problema lo reproduje corriendo tu código. La corrección es una propuesta sin probar |
| **Por lectura** | Lo vi en el código, no lo ejecuté |

| Prioridad | Criterio |
|---|---|
| P0 | Impide compilar o hace que el avión se comporte al revés |
| P1 | Un sistema muestra o hace algo incorrecto |
| P2 | Función incompleta |
| P3 | Limpieza y mantenimiento |

## Resumen

| ID | Qué pasa | Prioridad | Estado |
|---|---|---|---|
| C1 | Un clon nuevo no compila: falta `.gitmodules` | P0 | Aplicado |
| C2 | Con flaps 2, 3 o FULL a 140 kt el avión pierde altura solo | P0 | Aplicado |
| C3 | Alpha floor levanta la nariz durante la pérdida | P0 | Aplicado |
| C4 | El A/THR le quita el TOGA a alpha floor | P0 | Aplicado |
| C5 | El avión sube a 6,000 ft/min con 0 nudos | P0 | Aplicado |
| C6 | La falla de N1 se muestra como "NORMAL" | P1 | Aplicado |
| C7 | N1, N2, EGT y FF ignoran al A/THR y a alpha floor | P1 | Aplicado |
| C8 | Sin hidráulica, el avión responde igual | P1 | Aplicado |
| C9 | Viento de frente aumenta la IAS | P1 | Aplicado |
| C10 | El integrador del A/THR nunca se reinicia | P1 | Aplicado |
| C11 | "Weight on wheels" no se activa al aterrizar | P1 | Aplicado |
| C12 | Los avisos "20" y "10" nunca aparecen | P1 | Aplicado |
| C13 | Vibración y stall de compresor no quitan empuje | P1 | Aplicado |
| C14 | El auto-trim no hace nada | P1 | Aplicado |
| C15 | VLS no depende de los flaps reales | P1 | Aplicado |
| C16 | El piloto automático sigue activo con elevador trabado | P1 | Aplicado |
| C17 | La protección de alta velocidad solo es un letrero | P1 | Aplicado |
| C18 | HDG no sostiene el rumbo con un motor | P1 | Aplicado |
| C19 | El factor de carga nunca baja de 1 G | P1 | Aplicado |
| C20 | "ELEC EMER CONFIG" puede salir dos veces | P2 | Aplicado |
| C21 | CLR y RCL no hacen lo que su nombre indica | P2 | Aplicado |
| C22 | Fases ROLLOUT y LANDING inalcanzables | P2 | Aplicado |
| C23 | Los callouts no se repiten tras una ida al aire baja | P2 | Aplicado |
| C24 | La turbulencia depende del reloj de la computadora | P2 | Aplicado |
| C25 | El CI no instala SDL2 | P1 | Aplicado |
| C26 | Botón SPD sin efecto | P2 | Aplicado |
| C27 | ECAM con pasos repetidos | P2 | Aplicado |
| C28 | STALL aparece en ley normal aunque la protección lo evita | P1 | Aplicado |

---

## Estado de la aplicación (30 dic 2026)

Todas las correcciones C1 a C27 están aplicadas en el árbol de trabajo de `main`, sin commit. Features (sección 2) y limpieza (sección 3) quedan pendientes.

**El parche no aplicaba tal cual.** `git apply` respondía `corrupt patch at line 15`: las líneas de contexto vacías habían perdido su espacio inicial y el último bloque (`ui_panels.cpp`) estaba truncado. Lo apliqué con las líneas vacías reparadas y sin ese bloque. Ese bloque solo quitaba espacios finales, así que los quité directamente.

**Cómo quedó cada corrección fuera del parche:**

| ID | Qué hice |
|---|---|
| C5 | Fórmula propuesta: senda = IAS × sen(cabeceo), menos hundimiento por debajo de VLS o pasado AoA 15°. Las ganancias de ALT y V/S se escalan con la velocidad para conservar la ganancia del modelo anterior. En el suelo la V/S no baja de 0, para que no salga PULL UP con el avión estacionado |
| C14 | El bloque se movió después de ALT y V/S. En vez de un objetivo fijo, el trim integra la orden del AP (máximo 0.3°/s), así que con el tiempo carga el elevador sostenido y la orden del AP vuelve a cero. La falla de trim descontrolado sigue apagando el auto-trim sin reactivarlo: falta decidir si eso es intencional |
| C15 | `update()` recibe `flaps`. `flaps_est` borrado |
| C16 | Código propuesto. La detección de "AP OFF" ya no incluye `spd_mode`, así que apagar A/THR no lo dispara |
| C17 | En ley normal, orden de nariz arriba de 0.03 por nudo de exceso sobre 340 kt o M 0.82, con tope de 0.6. La nariz abajo del piloto se ignora mientras actúa |
| C18 | Término integral en HDG (0.05, con tope de ±10° de alabeo), que solo integra con menos de 10° de error. El timón sigue pendiente en F2 |
| C19 | `nz = cos(cabeceo) / cos(alabeo) + 0.03 × tasa de cabeceo`, alabeo limitado a ±80° |
| C20 | Un solo aviso 810 para las dos causas. Los pasos cambian según la causa. ID 952 borrado |
| C21 | CLR reconoce, quita los avisos cuya falla ya desapareció y oculta los que siguen activos. RCL vuelve a mostrar los ocultos. Las memos no se tocan |
| C22 | `detectFlightPhase` recuerda la fase anterior: rápido en el suelo después de APPROACH o LANDING es ROLLOUT, y debajo de 50 ft con tren abajo viniendo de APPROACH es LANDING. Dejó de ser `const` |
| C23 | Cada callout se rearma 200 ft por encima de su altura. RETARD, arriba de 220 ft |
| C24 | Turbulencia y cizalladura usan el tiempo simulado acumulado. `prim_core.cpp` ya no incluye SDL, así que el núcleo compila sin SDL |
| C25 | `vcpkg.json` creado. El workflow usa `$VCPKG_ROOT`, `shell: bash` en los pasos con `\` y `ls`, activa MSVC en Windows (`ilammy/msvc-dev-cmd`) y agrega `pkg-config` y `libxext-dev` en Linux |
| C26 | SPD enciende y apaga A/THR junto con el modo |
| C27 | El ECAM muestra cada paso una sola vez |
| C28 | La encontró la prueba de ley normal: la protección mantenía el AoA entre 11.4° y 14.5°, pero STALL se encendía igual. Ahora STALL solo sale en ley alterna o directa, como en el A320 |

**Verificación:** la app compila y enlaza en Windows con MSVC 14.43 (`cmake-build-debug`). El target `prim_tests` corre 30 escenarios y todos pasan, entre ellos: FULL a 140 kt con ALT se queda en 3,000 ft, ALT sostiene ±50 ft a 10,000 y a 37,000 ft, la pérdida en ley directa termina en −3,150 ft/min, HDG con un motor queda a 0.5° tras 90 s, la picada a TOGA llega a 343 kt como máximo, empujar a fondo da −0.63 G, y en la aproximación salen 20, 10 y RETARD, y se alcanzan LANDING y ROLLOUT. No revisé la interfaz a simple vista ni corrí el CI.

---

## Aplicar el parche

Desde la raíz del repo, en una rama nueva:

```bash
git checkout -b fix/v1.2
git apply --check syssim-correcciones.patch
git apply syssim-correcciones.patch
git submodule update --init
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

En Windows agrega `-DCMAKE_TOOLCHAIN_FILE=[ruta-a-vcpkg]/scripts/buildsystems/vcpkg.cmake` al primer comando de `cmake`.

**Resultado esperado:** `--check` no imprime nada, el submódulo descarga ImGui en `922a11f` y la compilación termina con `Built target PRIM_sim`.

Lo probé en un clon limpio en Linux. No lo probé en Windows ni en macOS, y no revisé la interfaz con los cambios a simple vista.

### Antes y después

| Prueba | Antes | Con el parche |
|---|---|---|
| Nivelado a 140 kt, flaps FULL, ALT en 3,000 ft, 60 s | Baja a 824 ft | Se queda en 3,000 ft |
| Aproximación con FULL a 140 kt y −700 ft/min | "PULL UP", nariz a −9° | Callouts completos, nariz a −3.5° |
| Alpha floor con A/THR en 100 kt, 5 s | Cae de 160 a 124 kt | Cae de 160 a 151 kt, igual que sin A/THR |
| Alpha floor en ley directa, manos fuera, 6 s | Cabeceo sube de 18° a 30° | Cabeceo se queda en 18° y AoA baja a 13° |
| N1 con A/THR pidiendo 330 kt | 68 % | 100 % |
| 60 kt de viento, de frente y de cola | 275 y 224 kt | 250 kt en ambos |
| Sin hidráulica, palanca a la derecha | Alabea a 56° | No se mueve, ley directa |
| Vibración alta, 60 s | 250 kt | 235 kt |
| Stall de compresor, 60 s | 250 kt | 196 kt |

---

## 1. Correcciones

### P0

#### C1. Un clon nuevo no compila
- [x] Aplicar
- **Dónde:** raíz del repo.
- **Causa:** `external/imgui` está registrado como submódulo, pero no existe `.gitmodules`. Git responde `No url found for submodule path 'external/imgui'` y CMake no encuentra `imgui.cpp`. En tu máquina funciona porque ya tienes la carpeta.
- **Corrección:** crear `.gitmodules`:

```ini
[submodule "external/imgui"]
	path = external/imgui
	url = https://github.com/ocornut/imgui.git
```

#### C2. Los flaps activan la protección de ataque
- [x] Aplicar
- **Dónde:** `prim_core.cpp`, línea 720.
- **Causa:** los flaps suman hasta 12° al ángulo de ataque, pero la protección siempre entra a 11°. Al extenderlos, el PRIM cree que hay riesgo de pérdida y baja la nariz. En vuelo real, a la misma velocidad, los flaps reducen el ángulo necesario.
- **Efecto:** el aterrizaje que recomienda tu README (CONF FULL, 130 a 140 kt) termina en "PULL UP".
- **Corrección:**

```cpp
float target_aoa = s.pitch_deg * 0.4f + speed_factor * 8.0f - flaps_lift_bonus * 0.4f;
```

- **Nota:** el factor 0.4 es un ajuste mío para que FULL a 140 kt quede cerca de 1°. Es un número de calibración, no un dato del avión.

#### C3. Alpha floor levanta la nariz
- [x] Aplicar
- **Dónde:** `prim_core.cpp`, líneas 442 a 448.
- **Causa:** suma `+0.4` de cabeceo cuando el ángulo de ataque ya es excesivo, y eso profundiza la pérdida. En un Airbus, alpha floor solo ordena empuje TOGA.
- **Corrección:** eliminar `alpha_floor_pitch`.

#### C4. El A/THR anula el TOGA de alpha floor
- [x] Aplicar
- **Dónde:** `prim_core.cpp`, líneas 491 a 515.
- **Causa:** primero se asigna TOGA y después el bloque de A/THR sobrescribe el valor.
- **Corrección:** mover alpha floor después del A/THR para que tenga la última palabra.

#### C5. La pérdida no tiene consecuencias
- [x] Diseñar
- [x] Implementar
- **Dónde:** `prim_core.cpp`, línea 645.
- **Causa:** la velocidad vertical sale solo del cabeceo (`pitch * 200`). La velocidad y la sustentación no intervienen.
- **Prueba:** ley directa, motores en ralentí y nariz a 30°. A los 60 s el avión tiene 0 kt y sigue subiendo a 6,000 ft/min.
- **Propuesta:** calcular la senda con la velocidad y restarle sustentación al pasar el ángulo crítico. Punto de partida, sin calibrar:

```cpp
const float ALPHA_CRIT = 15.0f;
float lift_ratio = clampf(s.ias_knots / vspeeds_.vls, 0.0f, 1.0f);
if (s.aoa_deg > ALPHA_CRIT) {
    lift_ratio *= clampf(1.0f - (s.aoa_deg - ALPHA_CRIT) * 0.12f, 0.2f, 1.0f);
}
float climb_vs = s.ias_knots * 101.27f * std::sin(s.pitch_deg * 3.14159f / 180.0f);
float sink_vs  = -6000.0f * (1.0f - lift_ratio * lift_ratio);
float target_vs = climb_vs + sink_vs;
```

- **Cuidado:** cambia la ganancia de ALT y V/S, que hoy están ajustadas al modelo de 200 ft/min por grado. Resuelve C15 antes, porque usa `vls`.
- **Listo cuando:** en ley directa la pérdida termina en descenso, y en ley normal ALT sigue sosteniendo ±50 ft.

### P1

#### C6. La falla de N1 aparece como "NORMAL"
- [x] Aplicar
- **Dónde:** `prim_core.cpp`, líneas 248 y 316.
- **Causa:** los dos avisos usan el ID 900. El memo sobrescribe el texto y el nivel, y como la falla quedó retenida, el ECAM muestra "NORMAL".
- **Corrección:** usar el ID 1000 para el memo.

#### C7. Los instrumentos de motor ignoran el empuje real
- [x] Aplicar
- **Dónde:** `prim_core.cpp`, líneas 746 a 749.
- **Causa:** N1, N2, EGT y flujo se calculan con `pilot.thrust`, la palanca, y no con lo que ordenan A/THR o alpha floor.
- **Corrección:** usar el empuje ordenado, antes de descontar motores apagados.

#### C8. Perder toda la hidráulica no afecta
- [x] Aplicar
- **Dónde:** `prim_core.cpp`, líneas 33 y 452.
- **Causa:** ELAC y SEC se marcan caídos, pero la ley se decide con las fallas (`f.elac1_fail`) y no con la disponibilidad.
- **Corrección:** decidir la ley con `elac1_avail`, `elac2_avail` y `sec1_avail`, y congelar las superficies sin hidráulica.
- **Pendiente relacionado:** apagar los dos motores no quita presión hidráulica. Ver F3.

#### C9. El viento empuja la velocidad indicada
- [x] Aplicar
- [ ] Implementar velocidad sobre el suelo (F6)
- **Dónde:** `prim_core.cpp`, líneas 692 a 696 y 706.
- **Causa:** el viento de frente suma velocidad, al revés que tu comentario. Además, un viento constante no cambia la IAS: cambia la velocidad sobre el suelo y la deriva.
- **Corrección:** quitar el término. Con el parche, el viento deja de tener efecto hasta que exista F6.

#### C10. El integrador del A/THR no se reinicia
- [x] Aplicar
- **Dónde:** `prim_core.cpp`, líneas 498 y 513.
- **Causa:** son dos variables `static` distintas con el mismo nombre. La segunda se pone en cero y la primera conserva el error acumulado.
- **Corrección:** convertirla en miembro, `thrust_integrator_`. El parche hace lo mismo con `alpha_floor_engaged`, que también era `static`.

#### C11. El avión no sabe que aterrizó
- [x] Aplicar
- **Dónde:** `prim_core.cpp`, línea 482.
- **Causa:** exige menos de 80 kt. Al tocar a 123 kt el valor sigue en falso.
- **Corrección:** 0 ft y tren abajo.

#### C12. "20" y "10" nunca se ven
- [x] Aplicar
- **Dónde:** `prim_core.cpp`, líneas 897 a 901.
- **Causa:** RETARD los sobrescribe en el mismo cuadro.
- **Corrección:** mostrar RETARD solo cuando no haya otro callout activo.

#### C13. Vibración y stall de compresor solo avisan
- [x] Aplicar
- **Dónde:** `prim_core.cpp`, líneas 527 a 541.
- **Causa:** los efectos están comentados porque la función no recibía `Faults`. También hay un `reinterpret_cast` de `FlightControlStatus` a `Faults` que nadie usa y que sería inválido si se leyera.
- **Corrección:** pasar `const Faults& f` y activar tus factores (0.85 y 0.5). `main.cpp` se actualiza igual.
- **Pendiente:** el factor afecta el empuje total aunque falle un solo motor. Se resuelve con F1.

#### C14. El auto-trim no hace nada
- [x] Corregir
- **Dónde:** `prim_core.cpp`, líneas 349 a 356.
- **Causa:** usa `effective_pitch` antes de que ALT y V/S lo calculen, así que normalmente vale 0. El signo también está invertido: compensaría en contra del mando.
- **Propuesta:** mover el bloque después de los modos verticales y usar un objetivo positivo.
- **Además:** una falla de trim descontrolado apaga el auto-trim y no lo reactiva al quitarla. En las pruebas el trim se quedó en 1.5°. Conviene decidir si eso es intencional.

#### C15. Velocidades características equivocadas
- [x] Corregir
- **Dónde:** `prim_core.cpp`, líneas 81 a 83.
- **Causa:** supone CONF 3 por debajo de 180 kt y limpio por arriba, sin mirar los flaps. A 170 kt sin flaps muestra VLS 85, cuando el valor limpio del programa es 115. BUSS usa la misma suposición.
- **Propuesta:** pasar `FlapsPosition flaps` a `update()` y borrar `flaps_est`.

#### C16. El piloto automático no se desconecta con fallas
- [x] Corregir
- **Dónde:** `prim_core.cpp`, línea 85 en adelante.
- **Causa:** el ECAM ordena "AP OFF" con elevador trabado, pero ALT sigue activo. Tampoco se desconecta si mueves la palanca a fondo: el mando se ignora.
- **Propuesta:** antes de detectar la desconexión:

```cpp
bool stick_override = std::abs(pilot.pitch) > 0.5f || std::abs(pilot.roll) > 0.5f;
bool ap_must_drop = f.elevator_jam || f.aileron_jam || !hydraulics_ok
                 || fctl_status_.law == ControlLaw::DIRECT || stick_override;
if (ap_must_drop) {
    ap.hdg_mode = ap.alt_mode = ap.vs_mode = false;
}
```

- **Requiere:** separar AP y A/THR en la detección de la línea 86, que hoy incluye `spd_mode`. También hay que mover el cálculo de la ley antes de este bloque si cambia de lugar.

#### C17. La protección de alta velocidad no protege
- [x] Implementar
- **Dónde:** `prim_core.cpp`, línea 77.
- **Causa:** `high_speed_prot` solo se muestra. En las pruebas el avión llegó a 380 kt, el tope del programa.
- **Propuesta:** en ley normal, sumar una orden de nariz arriba proporcional al exceso.

#### C18. HDG deriva con un motor
- [x] Implementar
- **Dónde:** `prim_core.cpp`, líneas 370 a 380.
- **Causa:** el control es solo proporcional y no hay timón que compense. Tras 30 s con el motor 2 apagado el avión queda 15° fuera de rumbo.
- **Propuesta:** agregar timón (F2) y un término integral pequeño.

#### C19. El factor de carga no puede ser menor a 1
- [x] Corregir
- **Dónde:** `prim_core.cpp`, líneas 732 a 735.
- **Causa:** usa valores absolutos. Empujar a fondo marca 1.5 G. En QF72 la carga negativa es justo lo que lastimó a la gente, así que importa para ese escenario.
- **Propuesta:** `nz = cos(pitch) / cos(roll) + k * pitch_rate`, con signo, y límite de alabeo para no dividir entre cero.

#### C25. El CI no instala SDL2
- [x] Corregir
- [ ] Confirmar que pasa en las tres plataformas
- **Dónde:** `.github/workflows/build.yml`.
- **Causa:** no hay `vcpkg.json` y el workflow no instala SDL2 por ningún otro medio. Además, C1 lo detendría al descargar submódulos.
- **Propuesta:** crear `vcpkg.json`:

```json
{
  "name": "prim-sim",
  "version": "1.2.0",
  "dependencies": ["sdl2"]
}
```

- **Verificar:** no pude ver el historial de Actions ni probar vcpkg. La revisión de espacios finales también fallaba por 5 líneas de `ui_panels.cpp`, que el parche corrige.

### P2

- [x] **C20. Aviso eléctrico duplicado.** Los IDs 810 y 952 tienen el mismo texto (líneas 226 y 278). Unirlos en una sola condición.
- [x] **C21. CLR y RCL.** CLR reconoce el aviso, pero no lo quita. RCL borra los retenidos, cuando debería volver a mostrarlos (`ui_panels.cpp`, líneas 95 y 97). Una falla ya corregida sigue en pantalla hasta oprimir RCL.
- [x] **C22. Fases inalcanzables.** ROLLOUT queda tapada por TAKEOFF y LANDING nunca se devuelve (`prim_core.cpp`, línea 779). Distinguirlas con la fase anterior o con el empuje. Con C11 aplicado, el aterrizaje se detecta como TAKEOFF.
- [x] **C23. Callouts tras ida al aire.** Solo se reinician arriba de 3,000 ft (línea 826). Reiniciar cada uno al subir unos 200 ft por encima de su altura.
- [x] **C24. Turbulencia.** Usa `SDL_GetPerformanceCounter()`, cuya frecuencia cambia entre sistemas. Usar tiempo simulado acumulado para que sea repetible.
- [x] **C26. Botón SPD sin efecto.** Se ilumina en verde, pero no controla nada si A/THR está apagado.
- [x] **C27. ECAM con pasos repetidos.** Con ELAC 1 y 2 en falla, "FLT CTL LIMITED" y "LAND ASAP" salen dos veces.

---

## 2. Features pendientes

### Fallas que todavía no hacen nada

En v1.1 son 21 de 46. Con el parche quedan 18, porque la falla de N1 del motor 1 ya avisa, y la vibración y el stall del motor 2 ya quitan empuje.

| Grupo | Fallas | Efecto sugerido |
|---|---|---|
| Sensores motor 1 | N2, EGT | Mostrar "XX" en el ECAM y avisar |
| Sensores motor 2 | N1, N2, EGT | Igual que motor 1 |
| Motor 2 | Presión de aceite | Aviso igual al del motor 1 |
| Eléctrico | Generador APU, BAT 2, AC BUS 1, AC BUS 2 | Aviso y pérdida de los equipos de ese bus |
| RAT | Desplegada, en falla | Dar o quitar energía de emergencia y presión azul |
| Hidráulico | Bomba amarilla, depósito azul, depósito amarillo | Aviso y caída gradual de presión |
| Actuadores | Elevador derecho, alerón izquierdo, alerón derecho | Reducir autoridad de esa superficie |

- [ ] Sensores
- [ ] Motor 2: presión de aceite. Agregar también los avisos de vibración y stall, que hoy solo existen para el motor 1
- [ ] Eléctrico
- [ ] RAT
- [ ] Hidráulico
- [ ] Actuadores

Otras 14 fallas solo muestran su aviso. El parche les da efecto a dos: vibración y stall del motor 1.

### Sistemas

- [ ] **F1. Dos motores independientes.** `EngineData` tiene un solo juego de datos y el ECAM lo repite en ambas columnas. Usar `EngineData engine_data_[2]`. Con un motor apagado, hoy los dos muestran lo mismo.
- [ ] **F2. Timón.** `rudder_deg` existe pero no se usa. Agregar pedales, efecto en guiñada y compensación con un motor.
- [ ] **F3. Red eléctrica e hidráulica conectadas.** Motor da generador y bomba, bus alimenta computadoras, RAT entra si se pierde todo.
- [ ] **F4. SEC 2 y SEC 3.** Siempre aparecen disponibles y no tienen falla.
- [ ] **F5. Aerofrenos armados.** La casilla existe, pero no despliega nada al tocar pista. Depende de C11.
- [ ] **F6. Velocidad sobre el suelo y deriva.** Necesaria para que el viento vuelva a servir.
- [ ] **F7. Suelo.** Frenos, fricción y detección de impacto. Hoy la altitud solo se detiene en 0.
- [ ] **F8. ILS.** `ILSData` está declarada y no se usa. Requiere una pista y mostrar localizador y senda en el PFD.
- [ ] **F9. V1, VR, V2 y VAPP.** El PFD sabe dibujarlas, pero ningún control permite capturarlas.
- [ ] **F10. Pitot tapado.** Activa BUSS, pero la velocidad sigue siendo correcta. Debería congelarse o variar con la altitud.
- [ ] **F11. Extintores.** Permitir una segunda descarga, exigir apagar el motor y dar una probabilidad de que el fuego continúe. Hoy un clic siempre lo apaga.

### QF72 fiel

Es el escenario que inspiró el proyecto y el que más ganaría con un cambio de arquitectura.

- [ ] **F12. Separar estado real y sensores.** Hoy `Sensors` es a la vez el avión real y lo que leen las computadoras. Por eso inyectar un dato falso obliga a apagar la física. Propuesta: `AircraftState` para la física y `AdrData adr[3]` para lo medido.
- [ ] **F13. Tres ADR con votación.** Permitir picos en una sola unidad y comparar con las otras dos.
- [ ] **F14. Protección a velocidad de crucero.** Hoy solo actúa debajo de 200 kt (`prim_core.cpp`, línea 46), así que a FL370 no reacciona.
- [ ] **F15. Escenario con guion.** Crucero, picos de ángulo de ataque, picada, recuperación y registro de G.

### Audio

La guía y la lista de 37 sonidos ya están en `AUDIO_IMPLEMENTATION.txt`.

- [ ] Agregar SDL2_mixer a `vcpkg.json` y a `CMakeLists.txt`
- [ ] Crear `audio_manager.h` y `audio_manager.cpp`
- [ ] Conseguir los 37 archivos, con licencia que permita publicarlos
- [ ] Reproducir callouts solo al cambiar `current_callout`
- [ ] Prioridad: PULL UP, WINDSHEAR, STALL y después los demás
- [ ] Control de volumen y silencio

### Interfaz

- [ ] Reiniciar o cambiar de escenario sin cerrar el programa
- [ ] Pausa y velocidad de simulación
- [ ] Teclado y joystick. Hoy solo hay sliders
- [ ] Botón para quitar todas las fallas
- [ ] Mostrar la fase de vuelo. Se calcula y nunca aparece
- [ ] Guardar una grabación del vuelo en CSV

---

## 3. Limpieza y mantenimiento (P3)

### Repositorio

- [ ] **Quitar tu matrícula.** Está en el encabezado de los archivos de `src/` (menos `main.cpp`), en el README y en la guía de audio. Seguirá en el historial aunque la borres de `main`.
- [ ] **Agregar `LICENSE`.** Sin licencia, otras personas no tienen permiso claro de reutilizar el código. MIT es una opción común si quieres permitirlo.
- [ ] **Sacar `.claude/settings.local.json`** con `git rm --cached` y agregarlo a `.gitignore`.
- [ ] **Quitar rutas locales** `D:\...` de `AUDIO_IMPLEMENTATION.txt`.
- [ ] **README:** cambiar `YOUR_USERNAME/PRIM_sim` por la URL real y agregar `libsdl2-dev` (Ubuntu) y `sdl2` (Homebrew).
- [ ] **README:** suavizar "high-fidelity", porque el disclaimer dice que es un modelo simplificado.
- [ ] Unificar el nombre: el repo es Airbus_SysSim y el programa es PRIM_sim.
- [ ] Crear el release v1.2 con binarios.

### Código

- [ ] Borrar `DrawSystemsPanel` (`ui_panels.cpp`, línea 1729). Nadie la llama y duplica `DrawAircraftSystemsPanel`.
- [ ] Borrar `stall_speed_reduction`, `override_changed` y otras variables sin uso.
- [ ] Reemplazar los IDs numéricos de avisos por un `enum class AlertId`. Habría evitado C6.
- [ ] Dividir `ui_panels.cpp`, de 1,855 líneas, por pantalla.
- [ ] Separar `PrimCore`: las leyes de control por un lado y la física por otro.
- [ ] Usar un paso de simulación fijo. Hoy el resultado depende de los cuadros por segundo, por ejemplo en la línea 435.
- [ ] Compilar con `-Wall -Wextra` en el CI.

### Pruebas automáticas

El repo no tiene pruebas. El núcleo depende poco de SDL, así que se puede probar sin ventana.

- [x] Crear un target `prim_tests` (`tests/prim_tests.cpp`, corre con `ctest` y en el CI)
- [x] Ley normal, ralentí y palanca jalada: AoA estable cerca de 12° y sin STALL
- [x] Ley directa, misma maniobra: aparece STALL
- [x] FULL a 140 kt con ALT: sostiene altitud (C2)
- [x] Alpha floor con A/THR: N1 llega a 100 % (C4 y C7)
- [x] Cada falla del panel cambia al menos un aviso o un valor. Las 18 sin efecto están en la lista `pending` de la prueba: al darles efecto hay que quitarlas de ahí, o la prueba falla
- [x] No hay dos avisos con el mismo ID
- [x] Aproximación: salen los 12 callouts y RETARD

---

## 4. Sitio "Airbus SysSim por dentro"

El sitio usa el núcleo v1.1 sin cambios, así que también muestra estos errores.

- [ ] Recompilar el núcleo después de integrar v1.2
- [ ] Actualizar los conteos de fallas, la gráfica y los números de línea
- [ ] Revisar el texto sobre hidráulica y alpha floor
- [ ] Cambiar la aproximación a CONF FULL. Hoy usa flaps 1 para evitar C2
- [ ] Decidir si se comparte. Por ahora es privado

---

## 5. Orden sugerido

1. **v1.2, que compile y vuele bien:** aplicar el parche, C25, LICENSE, matrícula y README.
2. **v1.3, vuelo creíble:** C15, C5, C14, C16, C17 y C19, con sus pruebas.
3. **v1.4, sistemas completos:** F1, F2, F3 y las 18 fallas restantes.
4. **v1.5, cabina:** audio, joystick, reinicio y pausa.
5. **v2.0, QF72 fiel:** F12 a F15.

Haría las pruebas automáticas al inicio de v1.3. C5 cambia la base del modelo y sin ellas será difícil saber qué se rompió.