# Contributing to PvZ 2: RE

Thank you for your interest in contributing!

## Code of Conduct

Be respectful. This is an experimental, community-driven research project.

## How to Contribute

1. Fork the repository and create a feature branch from `main`.
2. Make your changes. C++20 is required.
3. Run `./compile.sh --no-assets` and ensure the build succeeds.
4. Open a Pull Request with a clear description of what changed and why.

## Coding Style

- Match the existing style in the file you edit.
- Use `clang-format` if available; otherwise follow the surrounding code.
- Keep headers in C-compatible style (`extern "C"` blocks) when exposing a C API.

## Reporting Bugs

- Search existing issues first.
- Include OS, compiler version, GPU info, and the relevant `config.ini` settings.
- Attach a short snippet from `compile.log` if applicable.

## Syncing from Upstream

We track the original `OptiJuegos/PvZ2Native` repository as `upstream`. To sync:

```bash
git fetch upstream
git merge upstream/main
```

Resolve conflicts carefully and test before pushing.

## License

By contributing, you agree that your code will be released under the MIT License.
