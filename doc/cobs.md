From the repository root:
```bash
cmake -S shared/protocols/tests \
      -B build/protocol_tests
```

> Configuration also generates `build/protocol_tests/compile_commands.json`.
Add `${workspaceFolder}/build/protocol_tests/compile_commands.json` to the
`compileCommands` list in your VS Code C/C++ configuration so the editor can
resolve `cobs.h` from `external/nanocobs` for the host test.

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
