# Graph editing and scripting

## Editor session

`lorrs::editor::Session` operates on real native objects via `CClassInfo`, `CProperty` and `CType`. It can bind a native object to an ID, select it, enumerate fields, edit a reflected value, edit a collection element, follow a bound mutable reference, return along navigation history, invoke a method and undo/redo reflected edits. A default-constructible registered class can be instantiated and owned by the session via `create`. It does not yet implement general object graph cloning/deletion or transactional arbitrary method side effects.

```cpp
lorrs::editor::Session session;
session.bind("guard", guard);
session.select(guard);
session.edit("health", std::any(90));
session.undo();
lorrs::editor::StreamBackend ui(std::cin, std::cout);
session.present(ui);
```

`edit_text` uses the Text codec for a value, verifies that the entire input was consumed, then validates before assignment. The session tracks object lifetime using `ObjectView`. A stale selection or stale undo target raises an error rather than dereferencing it. A native raw pointer may still dangle if its owner fails to maintain it; following is restricted to bound live objects. Native modifications and method side effects are not observed by undo history. There is no implicit cross-thread editing.

`Backend::present(Session&)` is injected at startup or supplied explicitly. No backend-specific compilation of the core is required. The stream backend and ncurses backend share `CommandModel`, which offers `set NAME VALUE`, `follow NAME`, `select ID`, `create CLASS ID`, `call NAME ARGS`, `back`, `undo`, `redo`, `list`, `quit`. Qt Widgets and ImGui adapters also exist as experimental SDK-gated targets, with tests intended to run when those SDKs are installed. Qt owns its event-loop integration; ImGui host code supplies the frame/render loop. Neither has been compiled in the delivery environment. All backends are early inspectors, not a complete graphical graph editing suite. Backend-independent semantics should be extended before toolkit-specific sophistication.

See `tests/editor.cpp` for a headless backend and command tests, `tests/terminal_pty.py` for the actual ncurses terminal test, and `examples/demo.cpp` for startup selection. Type-specific controls, rich custom value editors, complete collection mutation, full metadata self-editing and GUI equivalence remain work.

## JavaScript

The core `scripting::Session` implements engine-independent type conversion and object identity checks. `DuktapeEngine` optionally embeds Duktape and builds JavaScript wrappers for explicitly bound native objects. It exposes registered fields and methods by **programmatic** name. A list item can be bound as a typed script value; the adapter validates its target list rather than treating it as an arbitrary integer.

Run the demo with `--script` after enabling Duktape. The demo binds `hero`, `guard` and `soldier`, then evaluates `hero.model = soldier; hero.target = guard; hero.damage(12)`. The returned number and native member agree. Tests verify read/write, method calls, derived-object identity, null, rejected arguments and expired objects. Unsupported composite/custom values or invocation forms fail instead of silently coercing native types. JavaScript numeric conversion checks safe integer range, bounds, and appropriate value types.

The bridge is a trusted-script integration, not a security sandbox. It does not supply memory or instruction quotas, sandbox policies, arbitrary callbacks from C++ to JavaScript, or a complete structured-value marshaler. Do not use it for adversarial scripts. Duktape uses nonlocal error handling internally; unusual engine failures such as allocation failure are not exhaustively tested. The optional adapter uses the same runtime descriptors as the editor and serialization, not separately hand-written class-specific bindings. QuickJS-NG was considered but Duktape was selected for the available environment; the engine-neutral core does not depend on it.
