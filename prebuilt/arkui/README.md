# Local ArkUI prebuilt overrides

Drop ArkUI-X build products here and CI will overlay them on top of the
`assets/sys` tree taken from the official APK / ArkUI-X SDK.

Expected files (all produced by an ArkUI-X 6.0.x `build.sh` run):

```
prebuilt/arkui/arkComponent.abc     <- out/.../obj/foundation/arkui/ace_engine/
                                       frameworks/bridge/declarative_frontend/engine/jsi/arkComponent.abc
prebuilt/arkui/jsEnumStyle.abc      <- same directory
prebuilt/arkui/stub.an              <- out/.../gen/arkcompiler/ets_runtime/stub.an
```

Why: `PreloadArkComponent()` loads `arkComponent.abc` from the systemres dir
and `StageApplicationDelegate` extracts `sys/stub/arm64-v8a/stub.an`. Neither
file is shipped in the official ArkUI-X SDK, so without them the ArkTS
runtime never installs the global `Observed` (ArkUI V2 state management) and
AMCL's `feature_core` aborts during Evaluate.

Any file missing here is simply skipped by the workflow.
