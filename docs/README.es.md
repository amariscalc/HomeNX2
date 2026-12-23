# HomeNX2 0.4.8 alfa

Cliente nativo de Home Assistant para Nintendo Switch 2. C++20, SDL2 y API REST; no necesita navegador ni WebKit.

[English](../README.md) · [Desarrollo](development.md)

## Novedades

- Climatización: deslizador de temperatura y opciones de modo, ventilador, perfil y oscilación (según las capacidades de la entidad) en un único panel. A aplica la selección; B vuelve a la vista anterior. El panel permanece durante la actualización.
- Inicio: Alertas, En casa y Luces son botones. Presencia muestra personas y su estado; las luces permiten encender o apagar individualmente. Alertas muestra las incidencias detectadas.
- Interior: ilustración de la casa con acceso directo a estancias reales de Home Assistant, agrupadas por planta cuando está disponible. Se muestran los accesorios de la estancia seleccionada; no es un plano físico importado.
- Conserva la lectura automática de `servidor.json`, favoritos y asignaciones por servidor.

![Interior](images/interior-048.png)
![Climatización](images/climate-048.png)

Las capturas proceden de una instancia de escritorio con datos ficticios. El ejecutable de Switch 2, el acceso a un servidor real y el regreso a hbmenu siguen pendientes de comprobación en hardware.

## Compilación y uso

```bash
git clone https://github.com/amariscalc/HomeNX2.git
cd HomeNX2
bash switch2.sh
```

Se necesita Docker e imagen local ounce-devkit con libounce actualizado. Copia `dist/switch/HomeNX2/HomeNX2.nro` a la misma ruta bajo la raíz de la SD. El script comprueba la versión y los metadatos cuando Python está disponible. Mantén tu configuración.

Introduce la URL base de Home Assistant y un token de larga duración. Usa QR (verifica la huella completa del certificado antes de introducir credenciales), configuración manual o [servidor.ejemplo.json](../servidor.ejemplo.json) renombrado como `servidor.json`. Tras conectar correctamente, aparece Entrar en mi casa en los siguientes arranques.

**El token se almacena en texto plano en la SD.** No compartas el JSON ni las capturas que muestren credenciales. Prefiere HTTPS: HTTP local transmite el token sin cifrar y requiere consentimiento explícito.

## Controles

- Cruceta / táctil: elegir. A: abrir o aplicar. B: volver.
- L / R: cambiar pestaña. ZL / ZR: paginar estancias o listas (ZL en exterior restablece el indicador seleccionado).
- Y: exterior/interior o favorito. X: refrescar en Inicio, más acciones en listas. −: buscar. +: solicitar salida.
- Desde Inicio, selecciona Alertas, En casa o Luces para abrir sus ventanas. Pulsa A sobre una luz para cambiar su estado.

Autor: Alberto Antonio Mariscal Casado. Proyecto independiente, no afiliado a Nintendo ni Home Assistant.
