# SIREngine — Vertical Slice Demo (`Examples/VerticalSlice/`)

**[ES]** Demo jugable y editable autocontenida que integra todos los subsistemas de la Fase 4 bajo el presupuesto estricto de memoria UMA (512 MB en runtime / 1–2 GB en editor) y soporte gráfico desde **OpenGL 2.1 (GLSL 120)** hasta **OpenGL 4.6 Core (GLSL 330+)**.

**[EN]** Self-contained playable and editable demo integrating all Phase 4 subsystems under strict UMA memory discipline (512 MB runtime / 1–2 GB editor) and graphics support from **OpenGL 2.1 (GLSL 120)** through **OpenGL 4.6 Core (GLSL 330+)**.

---

## 1. Jugar la demo / Play the Demo

```bash
./out/Linux/local-ninja/Source/SIREngine \
  --scene Examples/VerticalSlice/level.tscn \
  --script Examples/VerticalSlice/player.sir \
  --mesh Examples/VerticalSlice/crystal.obj
```

- **[ES] Probar en piso mínimo OpenGL 2.1:** anteponer `SIR_GL_FORCE_21=1`.
- **[EN] Test on OpenGL 2.1 programmable floor:** prefix with `SIR_GL_FORCE_21=1`.

### Controles / Controls
- **`W A S D` / Flechas (Arrows):** mover al jugador (`Player`, nodo `0`) / move player (`Player`, node `0`).
- **`Espacio` (Space):** elevar/saltar / jump.
- **Ratón (arrastrar / rueda) o `Q`/`E`:** orbitar cámara y zoom / orbit camera and zoom.
- **Colisión AABB:** al tocar un cristal objetivo (`world_check_overlap`), suena SFX (`audio_play_sfx(1)`) y se reubica al lado opuesto.

---

## 2. Editar la escena en 3D / Edit the Scene in 3D

```bash
./out/Linux/local-ninja/Source/Editor/SIREditor \
  --view-scene Examples/VerticalSlice/level.tscn
```

- **Clic izquierdo / Left-click:** seleccionar nodo en 3D (*ray-picking* AABB).
- **`I / J / K / L / U / O`:** mover nodo seleccionado / move selected node.
- **`Ctrl+Z` / `Ctrl+Y`:** deshacer / rehacer (*Undo/Redo* acotado sin heap).
- **`Ctrl+S` / `F5`:** guardar atómicamente en `level.tscn` / atomic save to `level.tscn`.
