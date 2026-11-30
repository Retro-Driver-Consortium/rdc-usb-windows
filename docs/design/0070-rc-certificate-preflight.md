# 0070 - The release candidate collection tries a throwaway certificate first

**Status: Agreed under the maintainers' decision in roadmap question 2029.** The requested independent review checked and agreed the certificate preflight design against the release candidate script and its tests. The design follows task 13.7.

**Roadmap:** task 13.7 (the release candidate's collection finishes where it is run).

**What it was written from.**

- This repository on `wt/rcpkg`: `scripts/build-rc.ps1` (the collection, its steps and its exits), `tests/guests/rdcu-nt/make-package.ps1` (the `wdm-qemu` driver package, which makes and removes its own throwaway certificate), `tests/test-rc-preflight.ps1` (the host check), `docs/testing/rc-certificate-preflight.md` (what that check read).

## 1. What changes, and what stays

- **Changes.** Before its first step, `build-rc.ps1` creates one throwaway code-signing certificate in `Cert:\CurrentUser\My` with `make-package.ps1`'s own parameters (RSA 2048, SHA-1, the signature key spec, the Microsoft Enhanced Cryptographic Provider v1.0, a key that cannot be exported, valid from three years back to two years ahead), under `make-package.ps1`'s subject followed by `preflight` and an identifier new each run, and removes it at once: from `Cert:\CurrentUser\CA`, where `New-SelfSignedCertificate` also puts a public copy, and from `My` with its private key (`-DeleteKey`). Where the creation, a read of either store or the removal fails, it writes one line, `Certificate preflight failed: <cause>. Run the -Rc step in an interactive session.`, and exits 1. A new switch, `-PreflightOnly`, runs this check alone and exits 0 when it passes.
- **Stays.** Every step of the collection after the check, its order, its arguments, its outputs (`out\rc\`, `MANIFEST.txt`) and its signing hook; `make-package.ps1`, which still makes and removes its own certificate when it runs; the whole build (`build.ps1` without `-Rc`), which does not run the check.

## 2. Why before the first step

The first dry run of the final staging stopped at its last step: `make-package.ps1`'s `New-SelfSignedCertificate` was refused in a session that could not create a certificate in the user's store, after the whole build and every earlier collection step had passed (task 13.7). The check moves that refusal to the start, before any kit is looked for, any input read or `out\rc\` removed, so a session that cannot finish the collection stops before it replaces an earlier one.

## 3. What the check leaves behind

Nothing, when it passes. Each store's thumbprints are read before the creation; the removal uses the thumbprint returned by successful creation in both stores even when a later store read fails, and also scans for every certificate of this run's own subject whose thumbprint was not there before; a certificate that was there before, `make-package.ps1`'s and another run's included, is not removed, since none carries this run's identifier. The removal is in a `finally` block, so when creation throws after creating the certificate, cleanup still runs. An actual interruption (Ctrl+C) was not tested. Both removals are tried even when the first fails, so a refused `CA` removal does not leave the private key in `My` untried; each removal is checked by looking for the certificate again, and one still present is a failure. A failed removal exits 1 with its cause, which names the store, beside the creation's own error where that failed too; the user removes what is left by hand. This is the only thing the collection writes outside `out\` beside `make-package.ps1`'s own certificate (`scripts/build-rc.ps1`'s header).

## 4. How it is tested

`tests/test-rc-preflight.ps1` runs `build-rc.ps1 -PreflightOnly` in child processes with the certificate commands replaced by mocks, no real certificate made: the parameters match `make-package.ps1`'s and both removals are made; the creation refused; a store read refused; enumeration fails only after successful creation, both removals still made using the returned thumbprint; the `CA` removal refused with the `My` removal still made; the `My` removal refused; a certificate still present after its removal; creation throws after creating the certificate, both removals still made; a creation error and a refused removal together, both named; another run's certificate made meanwhile, kept. Each failure exits 1 with the one line of section 1; the pass exits 0 before the root or a kit is resolved. `docs/testing/rc-certificate-preflight.md` records the run. A real certificate, in an interactive session and in one that refuses it, is read when the release candidate is collected.
