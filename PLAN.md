# PLAN.md — RISC-V 32-bit 独自OS 設計書

本ドキュメントは、オンライン教材「OS in 1,000 Lines」（https://operating-system-in-1000-lines.vercel.app/ja/）の00〜17章をベースに、現在のディレクトリ（`/`）に構築するRISC-V（32-bit）向け独自OSの設計書である。

## 1. 教材の仕様サマリ（00〜17章）

OS in 1,000 Linesで実装・解説される機能は以下の通り。

| 章 | タイトル | 主な実装内容 |
|----|---------|-------------|
| 00 | はじめに | 1000行未満でOSをゼロから構築する方針 |
| 01 | 開発環境 | clang/lld/qemu/riscv32ターゲット, OpenSBI, `.gitignore`雛形 |
| 02 | RISC-V入門 | RISC-Vアセンブリ基礎 |
| 03 | OSの全体像 | マルチタスク/例外ハンドラ/ページング/システムコール/デバイスドライバ/ファイルシステム/シェル |
| 04 | ブート | SBI/OpenSBI, リンカスクリプト(`kernel.ld`), エントリポイント`boot`, ベースアドレス`0x80200000` |
| 05 | Hello World! | SBI `ecall` (Console Putchar EID #1), `printf` (`%d`/`%x`/`%s`), `common.c/h` |
| 06 | C標準ライブラリ | `memset`, `builtin_va_list`等, フリースタンディング |
| 07 | カーネルパニック | `PANIC`マクロ |
| 08 | 例外処理 | `stvec`/`sscratch`/`scause`/`stval`/`sepc`/`sstatus`, `trap_frame`, `sret`, `kernel_entry` |
| 09 | メモリ割り当て | `alloc_pages`, `__free_ram_end`, バンプアロケータ |
| 10 | プロセス | `struct process`, 協調的マルチタスク, `yield`, コンテキストスイッチ |
| 11 | ページテーブル | Sv32 (2段階), `map_page`, `satp`, `sfence.vma`, アイデンティティーマッピング, `info mem` |
| 12 | アプリケーション | `USER_BASE=0x1000000`, 生バイナリ実行イメージ, `shell.bin.o` (`_binary_shell_bin_*`) |
| 13 | ユーザーモード | S-Mode→U-Mode移行 (`sret`, `sepc`, `sstatus` `SPIE`), `SUM`ビット |
| 14 | システムコール | `ecall` + `scause==8` (`SCAUSE_ECALL`), `sepc += 4`, `SYS_PUTCHAR`/`SYS_GETCHAR`/`SYS_EXIT` |
| 15 | ディスク読み書き | virtio-blk (Legacyインタフェース), virtqueue (descriptor/available/used), MMIO `0x10001000` |
| 16 | ファイルシステム | tar (ustar) ファイルシステム, `fs_init`/`fs_lookup`/`fs_flush`, `SYS_READFILE`/`SYS_WRITEFILE` |
| 17 | おわりに | — |

不足機能（本書では非実装）: 割り込み処理（ポーリング）、タイマー/プリエンプティブマルチタスク、プロセス間通信、マルチプロセッサ対応。

## 2. システムアーキテクチャとメモリマップ

### 2.1 アーキテクチャ方針
- CPUアーキテクチャ: RISC-V 32-bit (RV32Iベース)
- 動作モード: S-Mode（カーネル特権モード）/ U-Mode（ユーザー非特権モード）
- ページング: Sv32（2段階ページテーブル、ページサイズ 4KB）
- マルチタスク: 協調的マルチタスク（プロセスが自発的に`yield`でCPUを譲る）
- 割り込み: 未使用（デバイスはポーリング）
- ファームウェア: OpenSBI（QEMU `-bios default`）、SBI経由でコンソール出力など
- エミュレータ: QEMU `qemu-system-riscv32`, `-machine virt`

### 2.2 メモリマップ
```
0x80200000  カーネルベース (__kernel_base) — OpenSBIがジャンプするエントリアドレス
            └─ .text / .rodata / .data / .bss （カーネルコード・データ）
            └─ .bss末尾 + 128KB = __stack_top （ブート時スタック）
0x80200000 〜 __free_ram_end  カーネルアイデンティティーマッピング範囲（仮想==物理）
0x1000000   USER_BASE — ユーザープログラムのロード基底アドレス（user.ldと一致）
0x10001000  virtio-blk MMIOレジスタ基底（VIRTIO_BLK_PADDR）
```

### 2.3 Sv32ページング方針
- カーネルは仮想アドレス == 物理アドレス（アイデンティティーマッピング）を採用し、ページング有効化後も同じコードを実行し続ける。
- 各プロセスは独立した1段階ページテーブルを持ち、カーネル領域は全プロセス共通でマッピングし、ユーザー領域はプロセスごとに個別にマッピングする。
- `satp`レジスタに `SATP_SV32 | (ページテーブル物理ページ番号)` を設定してページテーブルを切り替え、`sfence.vma`でTLBをフラッシュする。
- U-Modeからのユーザーポインタアクセスを許可するため、`sstatus`の`SUM`ビットをセットする。

## 3. ファイル構成と役割分担

教材の最終構成を踏襲しつつ、将来のGUI拡張（フレームバッファ描画・入力デバイス）を見越して役割ごとにモジュールを分割する。

```
.
├── PLAN.md                 # 本設計書
├── .gitignore              # ビルド生成物除外設定
├── Makefile                # (フェーズ1以降) ビルド統合
├── run.sh                  # QEMU起動スクリプト
├── kernel.ld               # カーネルリンカスクリプト（エントリ/メモリレイアウト）
├── user.ld                 # ユーザーアプリケーションリンカスクリプト
├── kernel.h                # カーネル定義（構造体・定数・CSRマクロ・宣言）
├── kernel.c                # カーネル本体（ブート/例外/スケジューラ/システムコール/ドライバ/FS）
├── common.h                # カーネル・ユーザー共通定義（va_list, printf宣言, システムコール番号）
├── common.c                # 共有ライブラリ（printf/memset/memcpy/strcmp/strtok等）
├── user.h                  # ユーザーランド関数宣言
├── user.c                  # ユーザーランドライブラリ（syscall/putchar/getchar/exit/readfile/writefile）
├── shell.c                 # コマンドラインシェル（ユーザーアプリ）
├── disk/                   # ファイルシステムの中身（tar化してディスクイメージに）
│   └── .gitkeep
├── gui/                    # （将来予約）フレームバッファ/入力デバイス用ディレクトリ
│   └── .gitkeep
├── build/                  # ビルド生成物（.elf/.bin/.map/.o/tar等）
└── qemu.log                # QEMUデバッグログ
```

役割分担:
- `kernel.ld` / `user.ld`: セクション配置・エントリポイント・ベースアドレス定義。
- `common.h` / `common.c`: カーネルとユーザーランドで共有する最小Cライブラリ（可変長引数マクロ、`printf`、`memset`等）。
- `kernel.h` / `kernel.c`: カーネル核心。ブート(`boot`), 例外ハンドラ(`kernel_entry`/`handle_trap`), スケジューラ(`yield`/`switch_context`), システムコール(`handle_syscall`), メモリ割り当て(`alloc_pages`), ページテーブル(`map_page`), virtio-blkドライバ, tarファイルシステム。
- `user.h` / `user.c`: ユーザーランド側システムコールラッパ（`ecall`発行、`putchar`/`getchar`/`exit`/`readfile`/`writefile`）。
- `shell.c`: ユーザーモードで動作するコマンドラインシェル。
- `run.sh`: clang（Homebrew llvm）でのクロスコンパイルとQEMU起動を統合。
- `gui/`: 将来のフレームバッファ描画・キーボード入力などGUI拡張用（現状は空ディレクトリで予約）。

## 4. 実装フェーズ計画

各フェーズは、実装完了後 QEMU で自動動作確認を行い、期待文字列をシリアル出力からgrepで検証する。`timeout`コマンドで無限ハングを防ぎ、ログを保存して検証する。

| フェーズ | 実装内容 | QEMU自動動作確認方法（期待文字列） |
|---------|---------|----------------------------------|
| P0 ブート＋Hello World | `kernel.ld`, `boot`エントリ, SBI `putchar`/`printf`, `kernel_main` | `Hello World!` / `1 + 2 = 3, 1234abcd` の出力 |
| P1 例外処理 | `trap_frame`, `kernel_entry`, `handle_trap`, `stvec`設定, `PANIC` | `unexpected trap scause=...` パニック出力（`unimp`命令誘発） |
| P2 ページング | `alloc_pages`, `map_page`, Sv32ページテーブル構築, `satp`設定, `sfence.vma` | QEMUモニタ `info mem` で `80200000 ... rwx` アイデンティティーマッピング確認 |
| P3 マルチタスク | `struct process`, `yield`, コンテキストスイッチ, アイドルプロセス | `starting process A` / `ABAB...` 交互出力 |
| P4 ユーザーモード | `USER_BASE`, 生バイナリイメージ展開, `sret`によるU-Mode移行, `SUM`ビット | QEMUモニタレジスタ `pc 01000010`（ユーザーアドレス） |
| P5 システムコール | `SYS_PUTCHAR`/`SYS_GETCHAR`/`SYS_EXIT`, `ecall`ディスパッチ, `sepc += 4` | `Hello World from shell!`（シェルからの`printf`経由出力） |
| P6 シェル | `shell.c`, プロンプト`> `, コマンド入力, `hello`/`exit`コマンド | `> hello` → `Hello world from shell!` |
| P7 virtio-blk | virtio-blkレジスタ操作, virtqueue初期化, ディスク読み書き | `virtio-blk: capacity is ... bytes` / `first sector: Lorem ipsum...` |
| P8 ファイルシステム | tar(ustar)パース, `fs_init`/`fs_lookup`/`fs_flush`, `SYS_READFILE`/`SYS_WRITEFILE` | `file: hello.txt, size=...` / `readfile`コマンドでファイル内容表示 |

### 共通の自動検証手順（全フェーズ共通）
1. `run.sh` を実行し、QEMUを `timeout 10` で囲む（無限ハング防止）。
2. シリアル出力をファイルにリダイレクトし、`grep` で期待文字列を検証。
3. 検証失敗またはタイムアウト時は非ゼロ終了とし、フェーズ未完了とする。

例（シェル風擬似）:
```
timeout 10s ./run.sh > serial.log 2>&1 || { echo "QEMU timeout/hang"; exit 1; }
grep -q "Hello World!" serial.log || { echo "expected string not found"; exit 1; }
```

## 5. ローカル環境の調査結果

| 項目 | 結果 | パス / 備考 |
|------|------|-------------|
| OS | Darwin 27.0.0 (Apple Silicon, arm64) | `uname -a` |
| qemu-system-riscv32 | ✓ 存在 | `/opt/homebrew/bin/qemu-system-riscv32` (v11.1.3) |
| clang (riscv32対応) | ✓ Homebrew llvm | `/opt/homebrew/opt/llvm/bin/clang` (`riscv32`ターゲットあり) |
| clang (Apple純正) | ✗ riscv32非対応 | `/usr/bin/clang` は**使用しない**（`riscv32`ターゲットなし） |
| llvm-objcopy | ✓ 存在 | `/opt/homebrew/opt/llvm/bin/llvm-objcopy` |
| llvm-objdump | ✓ 存在 | `/opt/homebrew/opt/llvm/bin/llvm-objdump` |
| llvm-readelf | ✓ 存在 | `/opt/homebrew/opt/llvm/bin/llvm-readelf` |
| lld / ld.lld | ✓ 存在 | `/opt/homebrew/bin/ld.lld` |
| make | ✓ 存在 | `/usr/bin/make` |
| 不足ツール | なし | Homebrew llvmパッケージで完結 |

### 必要なPATH設定（`run.sh` / Makefile 内で明示）
```sh
export PATH="$(brew --prefix)/opt/llvm/bin:$PATH"
CC=/opt/homebrew/opt/llvm/bin/clang
QEMU=qemu-system-riscv32
```

### clangコンパイルフラグ方針（教材04・05章準拠）
```
-std=c11 -O2 -g3 -Wall -Wextra \
--target=riscv32-unknown-elf \
-fuse-ld=lld -ffreestanding -nostdlib -fno-stack-protector \
-Wl,-Tkernel.ld -Wl,-Map=build/kernel.map -o build/kernel.elf
```

### QEMU起動オプション方針（教材04・15章準拠）
```
qemu-system-riscv32 -machine virt -bios default -nographic \
  -serial mon:stdio --no-reboot \
  -drive id=drive0,file=build/disk.tar,format=raw,if=none \
  -device virtio-blk-device,drive=drive0,bus=virtio-mmio-bus.0 \
  -kernel build/kernel.elf
```

## 6. 今後の拡張（GUI）への備え
- `gui/` ディレクトリを予約し、フレームバッファ描画・キーボード/マウス入力を後から追加しやすくする。
- ページテーブル・ユーザーモード・システムコールの枠組みは、GUIデバイスドライバを新たなシステムコールとして追加するだけで拡張可能。
- モジュール分割（`kernel.c`を役割ごとに分割）は、フェーズ完了後に段階的にリファクタリングする（本設計ではまず教材準拠の単一`kernel.c`で開始し、肥大化に応じて分割）。

---

以上が設計書である。本`PLAN.md`および更新した`.gitignore`を初回コミットした後、**ソースコード実装には入らず、ユーザーによるプラン審査（ステップ2）を待つ。**
