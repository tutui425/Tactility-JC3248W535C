# Histórico de versões — Guition JC3248W535C

Este arquivo registra somente estados do código cuja compilação completa foi confirmada. Alterações intermediárias que ainda apresentaram erros de build não são listadas como versões aprovadas; suas correções estão consolidadas na versão abaixo.

## [0.1.0-alpha] — 2026-12-19

**Estado:** compilação completa confirmada — ESP-IDF 6.1 / ESP32-S3.  
**Commit validado:** [3ba5860841b24e6399988dbd8048a772e4ee3ee9](https://github.com/tutui425/Tactility-JC3248W535C/commit/3ba5860841b24e6399988dbd8048a772e4ee3ee9)  
**Branch:** `feature/guition-jc3248w535c`

### Alterações incluídas

- Adicionado o perfil DeviceTree da placa Guition JC3248W535C.
- Integrado o driver de display AXS15231B com interface QSPI e API de display do Tactility.
- Integrado o driver de touch AXS15231B pela interface I²C, usando o endereço do dispositivo definido no DeviceTree.
- Adicionados bindings e configurações DeviceTree para display e touch.
- Adicionada a dependência do componente oficial Espressif `esp_lcd_axs15231b`.
- Ajustadas as configurações de barramento QSPI e de panel I/O para compatibilidade com compilação C++ no ESP-IDF.
- Melhorado o tratamento de encerramento e limpeza de recursos do driver touch e do display.
- Documentadas as premissas de hardware, a pinagem considerada e os passos iniciais de bring-up.

### Firmware publicado

- [Tactility-0.1.0-alpha-Guition-JC3248W535C.bin](releases/Tactility-0.1.0-alpha-Guition-JC3248W535C.bin)
  - Nome: `Tactility-0.1.0-alpha-Guition-JC3248W535C.bin`
  - Versão/identificação: `0.1.0-alpha` — Guition JC3248W535C
  - Data do build: `2026-12-19`
  - Tamanho: `4.080.784 bytes`
  - SHA-256: `26c63c1cfe3bfab4edbaae5239c713d1efc417587b2cae592e787d1ce59295ba`
  - Commit de origem: [3ba5860841b24e6399988dbd8048a772e4ee3ee9](https://github.com/tutui425/Tactility-JC3248W535C/commit/3ba5860841b24e6399988dbd8048a772e4ee3ee9)
  - ESP-IDF: `v6.1`
  - Resultado: compilação completa confirmada (`2570/2570`, exit code `0`)
  - Teste físico: **não realizado**; a placa Guition JC3248W535C ainda não foi validada em hardware.

### Verificação de compilação

- Build: **2570/2570 — concluído**
- Exit code: **0**
- Driver de display: compilado
- Driver de touch: compilado
- DeviceTree: gerado
- `Tactility.elf`: linkedição concluída
- `Tactility.bin`: gerado
- Verificação de tamanho da partição: aprovada
- Tamanho do firmware: **4.080.784 bytes** (`0x3e4490`)
- Espaço livre na menor partição de aplicação: **50%**
- SHA-256 do firmware: `26c63c1cfe3bfab4edbaae5239c713d1efc417587b2cae592e787d1ce59295ba`

### Limitações conhecidas

- Esta versão está **compilada**, mas ainda não foi testada fisicamente na Guition JC3248W535C.
- Pinagem, inicialização real do painel, orientação/cores e funcionamento do touch ainda precisam de validação no hardware.
- A compilação não representa, por si só, validação funcional de Wi-Fi, Bluetooth, cartão SD ou aplicativos.

---

## Política deste histórico

Uma versão só deve ser adicionada aqui depois de existir evidência de compilação completa do commit correspondente. Quando houver uma nova versão aprovada, registrar o identificador do commit, as alterações incluídas, os dados do build e as limitações ainda pendentes.
