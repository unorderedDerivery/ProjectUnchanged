# UE 5.8 Korean editor smoke-test compatibility

UE 5.8.1 startup smoke tests compare English literal output with localized test-only strings. On a Korean (`ko-KR`) editor this produces false automation failures in `UE::UnifiedErrorTest` and `StructuredLogFormatTest`. `ko-KR/SmokeTestCompat.locres` provides the original English text only for those two internal test namespaces. `Config/DefaultEditor.ini` loads it for the editor; it does not change game localization or disable tests.

The resource contains source hashes from UE 5.8.1. Re-evaluate or remove it when upgrading Unreal: changed source hashes may cause affected translations to fall back to engine behavior. The override relies on the current editor language resolving to `ko-KR` (the system default here); other locales are not covered. To revert, remove the matching `LocalizationPaths` entry and this folder.
