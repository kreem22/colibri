# E2.2f retained harness-development failures

These are preserved execution artifacts, not findings against the accepted
validator or recorder. They document test-harness mistakes encountered
before the final source-bound passing runs. Final command lines and passing
results are in `qualification-commands.txt`.

The original shell invocation text for the early failed compiler iterations
and first two allocation controls was not retained as a separate artifact.
Their complete available compiler/run output and exit statuses are preserved
below; those command lines are not reconstructed or represented as exact.
The final bounded qualification commands are recorded verbatim.

| Attempt | Preserved artifact | Failure and correction |
|---|---|---|
| Initial independent harness compile | `independent-normal-build-initial-failure.log` | Incorrect relative include path; corrected to include the repository `c` directory. |
| Second independent harness compile | `independent-normal-build-second-failure.log` | Treated the relationship edge record as a union; corrected test construction to use the declared edge fields. |
| Expanded independent harness compile | `independent-normal-expanded-build-failure.log` | Duplicate local declaration in harness; removed the duplicate before final build. |
| Initial recorder integration compile | `recorder-integration-initial-failure.log`, `recorder-integration-initial-failure.status` | Passed a validator expectation where the recorder sink API requires its own expected-event type; corrected by maintaining separate expectations for independent validation and recorder sink verification. |
| First allocation campaign | `allocation-first-run.log`, `allocation-first-run.status` | The initial empty fixture did not establish a qualified positive baseline; the injected paths were fail-closed, but the control could not demonstrate recovery to complete. Rebuilt the fixture with a genuinely qualified nonempty expectation and ordering authority. |
| Second allocation campaign | `allocation-second-run.log`, `allocation-second-run.status` | Failure injection was fail-closed, but the non-injected control still lacked required positive sequence authority. Added the missing independent order assertion before final campaign. |

The final allocation logs show all 18 injected failures fail-closed and a
successful non-injected positive control. Final strict and sanitizer
integrations and semantic suites are separately logged; no prior failure is
overwritten by those results.
