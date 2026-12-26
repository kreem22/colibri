# C31-04A supplemental evidence

## C31-02B manifest locations

The historical C31-02B analysis names
`evidence/C31-01B-R3/A/manifest.json` as the accepted canonical Arm A
comparison input. Its pinned SHA-256 is
`92d75c893251a2d79712b38f0439f52c10fd3ef0c55a637a192305b72bc41b83`.

The C31-02B launch's own five-request output manifest is instead
`evidence/C31-02B/LAUNCH/raw/manifest.json`. The published
`evidence/C31-02B/LAUNCH/SHA256SUMS` contains the entry
`fbf0c7183ea83c75e8e3638be389feba4d027ca804fb1703ff28f342f2c04452  raw/manifest.json`;
the complete launch checksum set was verified against its files for this
assignment.

These are different artifacts with different roles: the R3 Arm A manifest is
the canonical identity reference, while the C31-02B `raw/manifest.json` is the
historical launch output. This supplemental note corrects and disambiguates
manifest-location references without rewriting either historical manifest or
any historical evidence.
