# Data sheet

| File | Content |
| --- | --- |
| `MX83C305_Datasheet.pdf` | The data sheet, for reading and printing |
| `MX83C305_Datasheet.md` | The same text in Markdown |
| `mx_example.asm` | Example code for a BIOS: RAM sizing, shadow RAM, cache on and off, warm start |

This is not a document by Macronix. It comes from BIOS code and from one board, so expect mistakes.

Assemble the example with UASM or JWasm:

```
uasm64 -bin mx_example.asm
```
