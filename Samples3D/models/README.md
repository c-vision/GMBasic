# Modelli della demo HereBeDragons

I due GLB sono **versionati** perché la demo `Samples3D/HereBeDragons.bas` deve funzionare da un
clone pulito. Poly Pizza serve i download tramite URL firmati (i path statici rispondono 403),
quindi uno script di download non sarebbe riproducibile: i file sono qui con licenza e SHA-256.

| File | Autore | Licenza | Sorgente | SHA-256 |
|---|---|---|---|---|
| `dragon-evolved.glb` | Quaternius | CC0 1.0 (pubblico dominio) | <https://poly.pizza/m/LlwD0QNUPj> | `f660d8f48be4ea3f39639f6206a0181127e7fe7503cb4bad8d07d27d80528f3a` |
| `capuchin.glb` | Poly by Google | CC BY 3.0 | <https://poly.pizza/m/29hG1_J1Uiq> | `0c622a0033ec1e6bb47014867f66798bec7d2e0043ed7c5b7c63852b860b5229` |

## Attribuzione richiesta (capuchin, CC BY 3.0)

> "Capuchin" by **Poly by Google**, licensed under
> [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/), via
> [Poly Pizza](https://poly.pizza/m/29hG1_J1Uiq). Nessuna modifica al modello.

Il drago è CC0: il credito è gradito ma non obbligatorio.

## Note

- I file sono quelli scaricati dalle pagine sorgente, senza modifiche.
- Le texture-foto `Samples3D/sky-sunset.png` e `Samples3D/terrain-grass.png` **non** sono
  versionate (provenienza non dichiarata): se mancano, il sample usa i due fallback versionati
  `Samples3D/sky-fallback.png` e `Samples3D/grass-fallback.png` (gradiente tramonto 64x160 e
  rumore verde 128x128, generati per la demo) al posto di fondo neutro e scacchiera interna.
- Verifica dell'integrità: `shasum -a 256 Samples3D/models/*.glb`.
