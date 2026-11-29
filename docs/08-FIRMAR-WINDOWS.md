# Firmar el instalador de Windows

Sin firma digital, Windows SmartScreen muestra «Windows protegió su PC» la primera vez que alguien abre el instalador
(se puede seguir con *Más información → Ejecutar de todas formas*). Con una firma, ese aviso desaparece o se reduce
conforme más personas lo descargan.

Desde junio de 2023 los certificados de firma de código ya no se entregan como archivo: la llave privada vive en una
memoria USB especial o en un servicio en la nube. Por eso hay que elegir un servicio que firme desde GitHub Actions.

## Opciones (de la más barata a la más cara)
1. **SignPath Foundation (gratis para software libre).** Firma proyectos de código abierto sin costo. Se solicita en
   signpath.org con el enlace al repositorio; revisan el proyecto y, si lo aprueban, dan acceso a su servicio y la
   firma sale a nombre de «SignPath Foundation». Es la opción recomendada para Jocker-MX.
2. **Azure Trusted Signing (Microsoft).** Unos 10 USD al mes. Revisa en su página si aceptan personas o empresas de tu país.
3. **Certificado OV o EV de una autoridad** (Certum, Sectigo, DigiCert…). Desde unos 100 hasta 400+ USD al año, con
   memoria USB o firma en la nube; es más difícil de conectar a GitHub Actions.

## Qué hacer con SignPath, paso a paso
1. Entra a **signpath.org** y llena la solicitud para proyectos de código abierto, con el enlace
   `https://github.com/chago2850-blip/Jocker-MX`.
2. Cuando te aprueben, te darán un **identificador de organización**, un **proyecto** y una **política de firma**, y podrás
   crear un **token de API**.
3. En GitHub: **Settings → Secrets and variables → Actions → New repository secret**, guarda el token como
   `SIGNPATH_API_TOKEN` y los otros datos como `SIGNPATH_ORGANIZATION_ID`, `SIGNPATH_PROJECT_SLUG` y
   `SIGNPATH_SIGNING_POLICY_SLUG`.
4. Avísale a quien mantenga el proyecto (o a Claude) para conectar el paso de firma en `.github/workflows/build.yml`:
   SignPath da el bloque exacto para GitHub Actions en su panel.

Mientras no haya firma, los instaladores siguen funcionando igual; sólo aparece el aviso de SmartScreen.

## macOS
La firma y notarización de Apple ya está conectada en la compilación; sólo faltan los certificados. Ver
[07-PUBLICAR-MACOS.md](07-PUBLICAR-MACOS.md).
