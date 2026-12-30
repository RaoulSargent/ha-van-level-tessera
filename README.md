# HA Van Level Tessera

A planned Tessera display plugin for HA Van Level and Motion. This project is not yet a working plugin and must not be used for levelling guidance.

The tile always displays an unavailable state; it has no live data or levelling calculations. Its display title is a per-tile option; backend-dependent settings are not implemented. This prototype is for development only; do not deploy it until compatibility has been validated and approval obtained.

Tile sizes range from `1x1` to `4x8`. On an eight-column layout, the tile occupies at most half the screen width; this limit does not hold for every grid configuration. Adaptive detail is not yet implemented.

## Set up

Not available yet. Screen registration and firmware deployment require compatibility checks, a recovery plan, and explicit approval.

## Target

- Tessera Screen Manager 0.4.136 and screen firmware 0.84.0; the corresponding Screen Manager source documents plugin API 0.38.
- Guition JC8012P4A1V3, ESP32-P4 v3.2, 1280 × 800.

## Provisional backend contract

The existing van application will eventually provide an additive, coherent guidance snapshot through Home Assistant: a status and reason, four corner lift values in millimetres, pitch, roll, and any required display context. Invalid, stale or disconnected guidance must be unavailable, never represented as zero or as current advice. The contract, entity delivery and freshness mechanism remain to be verified before live use.

The prototype must show a conspicuous mock label or an unavailable state; it must never present sample values as actual advice. Existing application entities, MQTT contracts and Lovelace card defaults must remain unchanged.

## Open questions

The exact version's editable tile options, entity subscriptions, writable Home Assistant settings, firmware build and recovery procedures remain to be verified. No setting parity or deployment compatibility is claimed. The Tessera release notes say its Guition 10.1-inch V3 touch fallback was not tested on real hardware.

## References

- [Version-matched Tessera plugin documentation](https://github.com/MaxGramser/homeassistant_espscreen/blob/screens-v0.4.136/docs/PLUGINS.md)
- [Tessera plugin development repository](https://github.com/MaxGramser/tessera-plugins)
- [HA Van Level and Motion](https://github.com/RaoulSargent/ha-van-level-and-motion)
