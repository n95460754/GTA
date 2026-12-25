# PlayStation 4 (jailbroken) homebrew: investigation

**Decision: not implemented and not shipped.**

## Constraints from the brief
- No dependence on proprietary Sony SDKs.
- No bypassing of security protections.
- Implement only if a technically and legally viable route exists.

## Findings
| Aspect | Situation |
|---|---|
| Toolchain | Open-source community toolchains (for example the LLVM-based OpenOrbis PS4 toolchain) can compile homebrew without Sony's SDK |
| Running homebrew | Requires the console's security to have been bypassed first (a jailbreak). That conflicts with the "no bypassing security protections" rule, regardless of who performs it |
| GPU access | The PS4 GPU is driven by Sony's proprietary GNM/GNMX libraries. Homebrew that renders with GPU acceleration usually loads proprietary system modules at runtime, which conflicts with "no proprietary Sony SDK" |
| Hardware | 8-core Jaguar CPU, 8 GB GDDR5, GCN GPU. Performance would be fine for this game |
| Testing | No console is available in this environment |

## Conclusion
There is no route that satisfies all three constraints at once. The codebase stays portable (C++17, no
platform calls outside `Platform/`, and a renderer interface with a GL ES–like feature level). An
independent community port would need only a new `Platform` and `Renderer` backend. We provide no
jailbreak-related instructions or code.
