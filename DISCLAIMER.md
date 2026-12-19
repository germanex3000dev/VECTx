# AI disclaimer

VECTx — including the native compiler introduced on the `compiled-backend`
branch — was created with substantial assistance from artificial-intelligence
tools. The author reviewed, built and tested the code, and the generated
programs are checked by an automated test suite, but the code is not
guaranteed to be free of mistakes.

In particular:

- The compiler emits a standalone C++ translation unit. That generated source
  carries its own AI-disclaimer banner, and `vectx --help` prints a short
  notice as well.
- Treat generated code as you would treat any machine-generated output: read
  it before depending on it, especially in production or security-sensitive
  settings.
- No warranty is provided. Use of VECTx, its compiler, and the programs it
  produces is at your own risk. See [LICENSE](LICENSE) for the legal terms.

This notice is kept in a separate file so it stays visible even when the
README is trimmed or the project is repackaged.
