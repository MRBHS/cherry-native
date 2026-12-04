# Evolved 272 — progresso

Entrega fechada: veja [272-report.md](272-report.md) (estado item por item) e [272-device-check.md](272-device-check.md) (roteiro no aparelho).

Build: `python work/v0270/gradle272.py apk` a partir da pasta que contém `work/` (`subst V:` → `work/v0270/source`). JVM: `work/v0270/jvm272.py`. Verificação: `python scripts/evolved_verify_272.py <apk> --build-tools <android build-tools>`.

O que ainda falta (marcado como "impossível nesta entrega" no relatório): §9 (Erick), §10 menos `DM_NVN_PASS_SPLIT` (`FRAME_STEP_120` e `DM_NVN_VIS_NEED` reprovam o verify), §11 (Longshot), a interface do Peanuts no lugar da 270 (§12) e os perfis/`reuse` de Switch 1 (§13).
