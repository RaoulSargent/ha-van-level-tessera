# HA Van Level Tessera

A proof-of-concept Tessera display plugin for HA Van Level and Motion. **Do not use it for levelling guidance.**

The tile reads pitch, roll, status and read time from the additive snapshot entity, plus movement, dimensions and tolerances from configured entities. It shows experimental lift calculations when its inputs are usable. The five-second snapshot age check does not prove that the sensor itself produced new measurements, and clock, disconnect and screen behaviour have not been verified end to end. This prototype is for testing only.

Tile sizes range from `1x1` to `4x8`; small tiles cannot show every reading. Several older configuration options are not yet used by this prototype.

## Set up

Not available yet. Screen registration and firmware deployment require compatibility checks, a recovery plan, and explicit approval.

## Target

- Tessera Screen Manager 0.4.136 and screen firmware 0.84.0; the corresponding Screen Manager source documents plugin API 0.38.
- Guition JC8012P4A1V3, ESP32-P4 v3.2, 1280 × 800.

## Provisional backend contract

The additive snapshot contains angles, status and the start time of the oldest contributing read. It does not contain a verified sensor measurement timestamp. Entity delivery and freshness remain to be verified before live use.

The display is a visual prototype and must not be used for levelling guidance. Existing application entities, MQTT contracts and Lovelace card defaults remain unchanged.

## Open questions

The exact version's editable tile options, entity subscriptions, writable Home Assistant settings, firmware build and recovery procedures remain to be verified. No setting parity or deployment compatibility is claimed. The Tessera release notes say its Guition 10.1-inch V3 touch fallback was not tested on real hardware.

## References

- [Version-matched Tessera plugin documentation](https://github.com/MaxGramser/homeassistant_espscreen/blob/screens-v0.4.136/docs/PLUGINS.md)
- [Tessera plugin development repository](https://github.com/MaxGramser/tessera-plugins)
- [HA Van Level and Motion](https://github.com/RaoulSargent/ha-van-level-and-motion)
