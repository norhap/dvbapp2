# Prueba experimental OpenSPA EGL: Vu+ Duo 4K

Esta capa es una base para el compilador de OpenSPA, no una imagen ni un
renderizador EGL terminado. Esta preparada para **OE-Alliance 5.5.1 / styhead**,
distribucion `openspa` y maquina `vuduo4k`. Su `.bbappend` reutiliza la receta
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
- Si `MACHINE_FEATURES` contiene `uianimation`, la receta oficial solicita
  `use-lv3ddriver.patch`. Esta capa proporciona una adaptacion de ese parche
  para el `main/Makefile.am` del commit fijado; mantiene el orden de enlace
  que busca el parche oficial. Si no se solicita, no se aplica.
- No incluye ni redistribuye los controladores o bibliotecas propietarios Vu+.

## Preparacion

Partir de un entorno OE-Alliance 5.5.1 funcional que ya incluya `meta-oe` y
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
bitbake -e enigma2 | grep -E '^(DISTRO|MACHINE|MACHINE_FEATURES|OVERRIDES|ENIGMA2_URI|SRC_URI|SRCREV|DEPENDS|EXTRA_OECONF|FILESPATH)='
```

Confirmar `openspa`, `vuduo4k`, el repositorio y commit fijados, las
dependencias `harfbuzz`, `virtual/egl`, `virtual/libgles2` y las dos opciones
`--enable-gles-shaders` y `--enable-vuplus-egl-provider`. Si existe otra capa
o configuracion local que sobrescriba estos valores, resolver el conflicto
antes de continuar.

Primero probar la receta, sin construir ni instalar una imagen:

```sh
bitbake -c compile enigma2
bitbake enigma2
```

Ante un fallo, conservar la tarea y su `log.do_*` correspondiente. Revisar
los registros antes de compartirlos: pueden contener rutas o informacion
privada del servidor.

## Limitaciones

La capa, la compilacion cruzada, el ABI de NXPL y el funcionamiento en el
receptor **todavia no se han validado con BitBake ni en un Vu+**. Las pruebas
existentes en GitHub usan Mesa y llamadas NXPL simuladas. El SDK de Duo 4K
inspeccionado incluye las bibliotecas pero no archivos `pkg-config` para EGL,
GLES2 o NXPL; el `configure` de esta rama intenta enlazarlas directamente.
Esta comprobacion de enlace no verifica la estructura ABI de NXPL.

No flashear una imagen de produccion ni activar una ruta EGL a partir de esta
prueba. Antes hay que resolver integracion, animaciones, transicion desde
framebuffer y pruebas en hardware.
