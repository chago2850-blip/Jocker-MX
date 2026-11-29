# Publicar la app de macOS firmada y notarizada

Sin esto, los instaladores de macOS se firman *ad-hoc* y macOS pide «Abrir de todos modos» la primera vez.
Con estos secretos configurados, cada compilación con `[publicar]` firma la app con tu **Developer ID**,
la envía a Apple para notarizarla y «grapa» el resultado al `.dmg`: se abre con doble clic en cualquier Mac.

## Qué necesitas
- Una cuenta del **Apple Developer Program** (99 USD al año).
- Un certificado **Developer ID Application** (Xcode → Settings → Accounts → Manage Certificates → «+», o en developer.apple.com).
- Una **contraseña de app** para tu Apple ID (appleid.apple.com → Inicio de sesión y seguridad → Contraseñas de app).

## Secretos del repositorio
En GitHub: **Settings → Secrets and variables → Actions → New repository secret**.

| Secreto | Qué poner |
|---|---|
| `MACOS_CERT_P12` | El certificado exportado como `.p12` (Llavero → clic derecho → Exportar), en base64: `base64 -i certificado.p12 \| pbcopy` |
| `MACOS_CERT_PASSWORD` | La contraseña con la que exportaste el `.p12` |
| `MACOS_SIGN_IDENTITY` | El nombre completo del certificado, p. ej. `Developer ID Application: Tu Nombre (ABCDE12345)` |
| `APPLE_ID` | El correo de tu Apple ID |
| `APPLE_TEAM_ID` | El Team ID de 10 caracteres (developer.apple.com → Membership) |
| `APPLE_APP_PASSWORD` | La contraseña de app |

Si falta alguno, la compilación sigue funcionando y sólo se salta la firma o la notarización (lo dice en el registro).

## Permisos que pide la app
La firma usa *hardened runtime* con `packaging/macos/entitlements.plist`: JIT para QML, micrófono (micrófono del DJ y tocadiscos del DVS) y cámara. Los textos que ve el usuario al pedir permiso están en `packaging/macos/Info.plist.in`.

## Comprobar un .dmg
```bash
xcrun stapler validate Jocker-MX-*.dmg
spctl -a -t open --context context:primary-signature -v Jocker-MX-*.dmg
```
