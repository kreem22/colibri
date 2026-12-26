# C31-05A Supplemental Measurement Reconciliation

This supplement is derived from the original C31-04A live A/B request manifests, not reconstructed from the rounded C31-04B table. The original C31-04B evidence remains unchanged; its checksum set was verified before this supplement was prepared.

The C31-04B Arm A natural-decode transcription is corrected here:

| Arm A artifact | Previously transcribed decode ms/token and tok/s | Manifest decode ms/token | Manifest decode tok/s |
|---|---:|---:|---:|
| `req-04-natural` | 66.89 / 14.95 | 65.162016 | 15.346364 |
| `req-05-natural` | 62.62 / 15.97 | 63.515378 | 15.744219 |

All Arm B decode observations are included below. Values are rounded to six decimal places from the manifest-derived fields.

| Arm B artifact | Decode ms/token | Decode tok/s |
|---|---:|---:|
| `req-01-pattern` | 60.460921 | 16.539609 |
| `req-02-pattern` | 62.848896 | 15.911178 |
| `req-03-pattern` | 65.398619 | 15.290843 |
| `req-04-natural` | 66.892088 | 14.949451 |
| `req-05-natural` | 62.624726 | 15.968134 |

Source-manifest SHA256 values are in `reconciliation/source_sha256.txt`. These remain descriptive decode observations from a single A/B pair. They are not a performance qualification and support no speedup claim or production adoption.
