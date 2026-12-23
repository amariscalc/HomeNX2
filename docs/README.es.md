<div align="center">
  <img src="../icon.jpg" width="100" alt="HomeNX2">
  <h1>HomeNX2</h1>
  <p><strong>Cliente nativo de Home Assistant para Nintendo Switch 2</strong></p>
  <p>0.4.0 alfa · C++20 y SDL2 · Español e inglés · Sin WebKit</p>
  <p><a href="../README.md">English</a> · <a href="development.md">Desarrollo y pruebas</a></p>
  <img src="images/home.png" width="900" alt="Inicio con indicadores de presencia, luces y temperatura">
</div>

Consulta la temperatura, revisa qué luces están encendidas y controla dispositivos con el Joy-Con. HomeNX2 dibuja la interfaz en la consola y consulta la API REST de tu propio Home Assistant. Puedes explorar la demo sin cuenta.

> **Versión alfa** — Las capturas son de escritorio con datos simulados. El repositorio incluye el código fuente. Queda por validar esta versión en Switch 2, incluida la salida a hbmenu.

## Compilación e instalación

Necesitas Linux o WSL2, Docker y una imagen local de [ounce-devkit](https://github.com/ouncebrew/ounce-devkit) con libounce y `switch2_rules`. La consola debe tener un entorno homebrew compatible.

```bash
git clone https://github.com/amariscalc/HomeNX2.git
cd HomeNX2
bash switch2.sh
```

El script usa la imagen `ounce-devkit` e instala las dependencias que falten dentro de un contenedor temporal. Si tu imagen tiene otro nombre, usa `IMAGE=mi-imagen:etiqueta bash switch2.sh`.

Copia **`dist/switch/HomeNX2/HomeNX2.nro`** a **`sdmc:/switch/HomeNX2/HomeNX2.nro`**. Conserva los ajustes existentes y abre HomeNX2 desde hbmenu.

## Conexión

1. Crea un token de acceso de larga duración en el perfil de Home Assistant. Usa una cuenta con los permisos mínimos necesarios.
2. Elige la configuración con el móvil. Conecta ambos dispositivos a la misma red wifi de confianza. El QR abre una página HTTPS temporal que caduca en tres minutos. No compartas la imagen.
3. Compara la huella SHA-256 completa del certificado del navegador con la de la consola. Si no puedes comprobarla, cancela y usa la entrada manual.
4. Introduce la URL base, por ejemplo `https://ha.example.org`, sin la ruta del panel. Pega el token y envía los datos. Comprueba el servidor en la consola y pulsa **A** para aceptar o **B** para cancelar.

El QR y la entrada manual mantienen el token en memoria durante la sesión. También puedes copiar [servidor.ejemplo.json](../servidor.ejemplo.json) como `servidor.json` junto al NRO. **Ese archivo guarda el token en texto plano.** No lo compartas. Si pierdes la consola, revoca el token.

Usa HTTPS siempre que puedas. HTTP local requiere autorización expresa y envía el token sin cifrar al servidor, incluso si usas el QR. Solo admite direcciones IPv4 privadas o nombres `.local` compatibles.

## Tu panel

<img src="images/interior.png" width="820" alt="Vista interior isométrica con seis indicadores">

Fija indicadores con **A**. El resto de los seis huecos se completa con tus favoritos de HomeNX2 y dispositivos disponibles. Cada URL tiene sus propios ajustes. El esquema interior es ilustrativo. HomeNX2 no importa automáticamente las habitaciones, los planos ni las tarjetas Lovelace.

La aplicación consulta los estados aproximadamente cada diez segundos. Puedes encender y apagar luces, interruptores, ventiladores y entidades `input_boolean` con confirmación. El resto es de lectura. Un guion indica que faltan datos y una interrogación indica un recuento parcial.

| Mando | Función |
| --- | --- |
| Cruceta o pantalla táctil | Navegar y elegir |
| A / B | Confirmar o volver |
| L / R | Cambiar de pestaña |
| ZL / ZR | Cambiar de página. En Inicio, ZL devuelve un indicador al modo automático |
| Y | Cambiar de vista o marcar un favorito en una lista |
| X / − | Actualizar o buscar |
| + | Solicitar la salida |

## Si algo falla

- Si falla la resolución de `.local` con HTTP, prueba la IP privada del servidor. Para HTTPS conserva el nombre que figura en el certificado.
- Si aparece 401, comprueba el servidor y la vigencia del token. Para errores TLS revisa la hora, el nombre y la cadena de certificados.
- Si el QR no abre, revisa el aislamiento entre clientes wifi y genera uno nuevo. No abras puertos en el router.

[Comunica un fallo](https://github.com/amariscalc/HomeNX2/issues) indicando versión, plataforma, pasos y error. Elimina tokens, códigos QR, nombres, planos y direcciones privadas de las capturas.

Creado por [Alberto Antonio Mariscal Casado](https://github.com/amariscalc). Proyecto independiente sin afiliación oficial con Nintendo ni Home Assistant. [Créditos y licencias de terceros](development.md#third-party-notices).
