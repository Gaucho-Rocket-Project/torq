From the repository root:
```bash
cmake -S shared/protocols/tests \
      -B build/protocol_tests
```

> Configuration also generates `build/protocol_tests/compile_commands.json`.
Add `${workspaceFolder}/build/protocol_tests/compile_commands.json` to the
`compileCommands` list in your VS Code C/C++ configuration so the editor can
resolve `cobs.h` from `external/nanocobs` for the host test.

On macOS, make the SDK path explicit in the compile database so the editor
can locate system headers such as `errno.h`:

```bash
cmake -S shared/protocols/tests -B build/protocol_tests \
      -DCMAKE_OSX_SYSROOT=macosx
```

In VS Code, use **C/C++: Select a Configuration** and select
**Host protocol tests (macOS)** when working on these tests. This configuration
uses Apple Clang and the macOS SDK. Use **Zephyr DAQ** or **Zephyr GSE** when
working on firmware. The local configuration's SDK path should match
`xcrun --show-sdk-path`.

Build:
```bash
cmake --build build/protocol_tests
```

Run:
```bash
ctest --test-dir build/protocol_tests \
      --output-on-failure
```

Once configured, you only need to run:
```bash
cmake --build build/protocol_tests && \
ctest --test-dir build/protocol_tests --output-on-failure
```
