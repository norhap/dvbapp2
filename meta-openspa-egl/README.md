# Prueba experimental OpenSPA EGL: Vu+ Duo 4K

Esta capa es una base para el compilador de OpenSPA, no una imagen ni un
renderizador EGL terminado. Esta preparada para **OE-Alliance 6.0**,
series `wrynose` o `blacksail`, distribucion `openspa` y maquina `vuduo4k`.
Su `.bbappend` reutiliza la receta
oficial `meta-oe/recipes-oe-alliance/enigma2/enigma2.bb` y la configuracion
`meta-vuplus`; no sustituye esas capas.

## Alcance

- Usa `norhap/dvbapp2`, rama `egl-next`, fijada al commit
  `f1e205497c41c5765f3670e204ac38802ec34453`. Para probar otro commit de esa
  rama, actualizar `SRCREV` en el `.bbappend`.
- Compila los componentes GLES y el proveedor NXPL experimental con las
  bibliotecas EGL/GLES del proveedor Vu+. **El framebuffer clasico sigue
  siendo el renderizador activo**: no se habilita presentacion EGL.
- No modifica otras maquinas ni distribuciones. Se recomienda usar un directorio
  de compilacion separado y no incorporar esta capa a un build de produccion.
- Dejar `ENABLE_E2EGL` desactivado y comprobar que `MACHINE_FEATURES` no
  incluya `e2egl`. La opcion de OE 6.0 esta pensada para un backend
  `--with-egl` que esta rama todavia no implementa. La capa detiene la
  configuracion de este objetivo si `e2egl` esta activo.
- La receta OE 6.0 aplica para OpenSPA su propio `swig-4.3.patch`; se ha
  comprobado que se aplica al commit fijado. El parche `use-lv3ddriver.patch`
  de la capa anterior para OE 5.5.1 no se utiliza en la receta 6.0 examinada.
- No incluye ni redistribuye los controladores o bibliotecas propietarios Vu+.

## Preparacion

Partir de un entorno OE-Alliance 6.0 funcional que ya incluya `meta-oe` y
`meta-brands/meta-vuplus`. Usar un build independiente configurado con
`DISTRO=openspa` y `MACHINE=vuduo4k`. Copiar esta carpeta `meta-openspa-egl`
a una ubicacion accesible del servidor de compilacion.

Desde el directorio de ese build, con su entorno BitBake cargado:

```sh
source env.source
bitbake-layers add-layer /ruta/absoluta/meta-openspa-egl
bitbake-layers show-appends | grep enigma2
```

Comprobar la configuracion efectiva antes de compilar:

```sh
set -o pipefail
bitbake -e enigma2 | grep -E '^(DISTRO|MACHINE|MACHINE_FEATURES|ENABLE_E2EGL|OVERRIDES|ENIGMA2_URI|SRC_URI|SRCREV|DEPENDS|EXTRA_OECONF)='
```

Confirmar `openspa`, `vuduo4k`, el repositorio y commit fijados, las
dependencias `harfbuzz`, `virtual/egl`, `virtual/libgles2` y las opciones
`--enable-gles-shaders` y `--enable-vuplus-egl-provider`. Verificar que
`ENABLE_E2EGL` no este activado, `MACHINE_FEATURES` no contenga `e2egl` y
`EXTRA_OECONF` no incluya `--with-egl`. Si existe otra capa o configuracion
local que sobrescriba estos valores, resolver el conflicto antes de continuar.

Primero probar la receta, sin construir ni instalar una imagen:

```sh
bitbake -c patch enigma2
bitbake -c compile enigma2
bitbake enigma2
```

Ante un fallo, conservar la tarea y su `log.do_*` correspondiente. Revisar
los registros antes de compartirlos: pueden contener rutas o informacion
privada del servidor.

## Limitaciones

La capa, la compilacion cruzada, el ABI de NXPL y el funcionamiento en el
receptor **todavia no se han validado con BitBake ni en un Vu+**. Las pruebas
existentes en GitHub usan Mesa y llamadas NXPL simuladas. La receta Vu+ de
OE 6.0 genera archivos `pkg-config` para EGL, GLES2 y NXPL. La comprobacion
de enlace no verifica la estructura ABI de NXPL.

Para diagnosticar la convivencia con las animaciones, una revision posterior
que incluya `OPENSPA_EGL_DIAGNOSTICS` puede registrar el contexto EGL actual del
hilo grafico al arrancar y alrededor del primer `gles_flush` normal y de los
primeros cuatro durante animaciones Vu+ activas.
Actualizar `SRCREV` para incluir ese codigo y exportar
`OPENSPA_EGL_DIAGNOSTICS=1` en el entorno del proceso Enigma2 antes de
arrancarlo. Buscar `[EGL diagnostics]` en su registro. El diagnostico solo
consulta el contexto del hilo grafico, no crea contextos ni cambia el
renderizador, y no detecta contextos activos en otros hilos. Desactivar la
variable despues de la prueba. El commit fijado arriba no incluye este codigo.
Para obtener las lineas de animacion, abrir y cerrar menus con las animaciones
Vu+ habilitadas; si no se activa ninguna animacion, esas lineas no apareceran.

Esta preparacion se ha contrastado con `oe-alliance-core` 6.0 en el commit
`4594621feb72df904b72ebd3ca40eb773a0e21c6`; comprobar posibles cambios si
se utiliza otra revision de OE 6.0.

No flashear una imagen de produccion ni activar una ruta EGL a partir de esta
prueba. Antes hay que resolver integracion, animaciones, transicion desde
framebuffer y pruebas en hardware.
