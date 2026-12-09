# Auditoría de arquitectura Terror

Se conservan Win32 y x64 en everything-terror.sln y fuentes originales bajo guardas TERROR. No se cambia el ancho de enteros de protocolo/BSP indiscriminadamente.

Salidas existentes:
- Win32: game/left4dead3_x86.exe; game/bin; game/left4dead3/bin.
- x64: game/left4dead3.exe; game/bin/x64; game/left4dead3/bin/x64.
- Objetos y bibliotecas: build_terror/$(Platform)/$(Configuration), runtime/lib/$(Platform)/$(Configuration).

Inventario reproducible: tools/audit_architecture.py, resultado architecture_audit.json (2978 unidades,249 candidatos; búsqueda estática no demuestra revisión completa de cada función).

Correcciones recientes:
- querycache ComputeHashIndex: se sumaba dirección de m_nOffsetMode en vez del valor m_nOffsetMode[i]. Además de fallar size_cast en64, claves iguales podían ir a buckets distintos en32. Se corrige el valor bajoTERROR; no se desactiva size_cast global.
- Alineación lightmaps y comparación de rangos de huesos: uintp en rutaTERROR conserva64 y32.
- XAudio pContext almacena índice pequeño de buffer: ida vía intp y vuelta checked size_cast<int>, sin reinterpretar direcciones reales como índices.
- Ya corregidos en trabajos previos: alineación hunk, offsets datamap ascensor y buffers red grandes en heap.

Pendientes:
- Clasificar todos los candidatos y ampliar análisis a aritmética de offsets, virtualtables/macros, empaquetado, callbacks WinAPI y alineación SIMD.
- Advertencias de sentinelas/handles no implican por sí solas truncamiento; revisar productor/consumidor juntos.
- FFmpeg avcodec/avformat/avutil/swscale actuales son AMD64 exclusivamente: architecture_dependencies.json. Win32 requiere libs y DLL x86 compatibles; no usar binarios64 en32 ni sustituir funcionalidad con stubs.
- Comprobar cada build real y runtime separado. La configuración disponible no prueba que compile o funcione.
- La entrada al mapa y movimiento siguen sin demostrarse; no declarar migración completa.

Segunda ronda: MakeFailCode/TaskFailureToString ya no convierten textos a int: registro de mensajes bajo TERROR, manteniendo FIELD_INTEGER. Prefetch de r_studiodraw y alineacion ValidStackAddress usan uintp bajo TERROR. El cierre posterior capturado no fue truncamiento: RecordAmmoForRound exigia inventario economico CSGO en armas Terror; se conserva recuento de municion sin consultar definiciones economicas. Prueba anterior guardada en launch_pointer_width_roundstart_report.json.
