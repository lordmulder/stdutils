# ParameterStr bounds regression

`ParameterParserRawBounds.vcxproj` builds a small ANSI/Unicode native fixture around the real parser source and a valid controlled CRT argv table. It checks the documented count, first/last token, count boundary, negative indexes, INT_MIN and INT_MAX. It intentionally uses a valid destination buffer.

`ParameterParserRegression.nsi` verifies the exported `ParameterStr` INT_MIN/INT_MAX behavior through NSIS 3.13, along with documented default, presence, empty, duplicate, quoted-value, count, empty-token, and GetAllParameters behavior. Compile/run with a matching plugin DLL in `Plugins/Release_Unicode`; Tiny uses the same Unicode host.

Native ANSI/Unicode test project configurations are available. Native ANSI NSIS integration requires an ANSI NSIS host. Build outputs should be directed outside the source tree.
