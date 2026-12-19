# Breaker Native BN32

Revisão de auditoria do núcleo BN31: corrige inversão de velocidade, incorpora estado/movimento independente da segunda raquete e respeita a sentinela de raquete oculta `#DC`. Foram retiradas duas regras de colisão/perda de bola que não estavam justificadas pelo trecho original convertido.

Teste host: `sh tests/host/test_bn31_core.sh` — `BN32_CORE_AUDIT_TEST: PASS`.

Não é ainda o jogo completo nem foi compilado com VBCC ou testado no WinUAE. Consulte `docs/BN-32-gameplay-core-audit.md` para âncoras, correções e pendências.
