LUMORA @VERSION@ – PSP用オールインワン・エミュレータ
=====================================================

Lumoraは、PSP用のスタートメニューです。GBA、ゲームボーイ（カラー）、
ファミコン（NES）、スーパーファミコン（SNES）、メガドライブ、マスターシステム、
ゲームギア、ネオジオポケット、PCエンジン、ワンダースワン、Atari Lynxの
ゲームを遊べるほか、メモリースティック内のPSP／PS1ゲームも一覧表示します。
プロジェクトページ: https://github.com/KSKHugo/lumora

Lumoraには、ゲーム、BIOS、PSPのファームウェアは一切含まれていません。
ご自身でバックアップしたデータのみを使用してください。


動作環境
--------
- カスタムファームウェア導入済みのPSP（ARK-5推奨）。カスタムファームウェアが
  ないと、PSPは自作ソフト（Homebrew）を起動できないため、Lumoraも起動
  できません。PSPのISOやPS1ゲームも、Lumoraからカスタムファームウェア経由で
  起動します。
- 全機種対応（PSP-1000／2000／3000／Go／Street）。PSP-1000（メモリ32 MB）では、
  容量の大きいGBAゲームでメモリが不足することがあります。


インストール
------------
1. PSPをUSBで接続します（「設定」→「USB接続」）。
2. このパッケージの「PSP」フォルダと「LUMORA」フォルダを、メモリースティックの
   いちばん上の階層にコピーします。既存のフォルダには追加されるだけです。
3. ゲームを対応するフォルダに入れます（下記参照）。Lumora Sync（下記参照）を
   使うと、より簡単です。
4. PSPで「ゲーム」→「メモリースティック」→「Lumora」を選びます。


ゲームの置き場所
----------------
  LUMORA/ROMS/GBA     Game Boy Advance        .gba
  LUMORA/ROMS/GB      Game Boy / Color        .gb .gbc
  LUMORA/ROMS/NES     NES / Famicom           .nes .fds
  LUMORA/ROMS/SNES    Super Nintendo          .sfc .smc
  LUMORA/ROMS/MD      Mega Drive / Genesis    .md .bin .gen .smd
  LUMORA/ROMS/SMS     Master System           .sms
  LUMORA/ROMS/GG      Game Gear               .gg
  LUMORA/ROMS/NGP     Neo Geo Pocket (Color)  .ngp .ngc
  LUMORA/ROMS/PCE     PC Engine               .pce
  LUMORA/ROMS/WS      WonderSwan (Color)      .ws .wsc
  LUMORA/ROMS/LYNX    Atari Lynx              .lnx
  ISO/                PSPゲーム               .iso .cso
  PSP/GAME/…          PSN・PS1・自作ソフトのEBOOT

  LUMORA/BIOS         BIOSファイル（任意。例：gba_bios.bin、lynxboot.img）。
                      BIOSがない場合、GBAエミュレータはフリーの代替BIOSを
                      使用します。


操作方法
--------
ホーム画面：
  ←/→            機種を選択（いちばん左に「お気に入り」タイル）
  ✕              開く／ゲームを起動
  △              ゲーム一覧で：カバー画像と紹介文つきの詳細
  □              すべてのゲーム一覧で：お気に入りに追加／削除
  ↓              「最近のゲーム」
  L/R            ページ送り。PSPゲームではカテゴリ（PSP／PS1／Homebrew）
  START          Lumoraの設定（下記参照）
  SELECT         全システムを検索（ゲーム一覧とブレード表示でも使えます）
  ◯              戻る／終了

検索：
  ✕で選んだ文字を入力、□で削除、△でスペース、SELECTで全消去。
  入力中に検索結果が表示されます。START（または「結果を表示」）で
  カバー画像つきの一覧を開き、✕で起動、△で詳細、◯で戻ります。
  ファイル名とPSPのタイトルに加え、Lumora Syncを一度使うと、タイトル・
  ジャンル・開発元・紹介文も、大文字・小文字やアクセントを区別せずに
  検索します。入力したすべての単語を含むものが表示され、名前に一致した
  ものが先に並びます。

ブレード表示（設定 → 表示 → ブレード）：
  L/R            システムを切り替え（スワイプ音つき）
  ↑/↓            ゲームを選択。←/→でページ送り
  ✕ △ □          起動／詳細／お気に入り（ゲーム一覧と同じ）
  リストの先頭で↑、または末尾で↓
                 「最近のゲーム」の行（←/→で選択、✕で起動）
  SELECT         検索　START：設定　◯：終了

設定（ホーム画面でSTART）：
  言語           本体設定 / Deutsch / English / Español / Français / 日本語
                 「本体設定」を選ぶと、PSPの本体の言語に合わせて表示します
                 （ドイツ語・英語・スペイン語・フランス語・日本語。それ以外の
                 言語では英語）。
  表示           クラシック（カルーセル）またはブレード（上記参照）
  サウンド       システム切り替え時のスワイプ音のオン／オフ
  電源オン時に起動
                 PSPの電源を入れると、Lumoraが自動で起動します（自動起動、
                 ARK-5が必要）。そのためにLumoraは、小さなプラグイン
                 PSP/GAME/LUMORA/LUMOBOOT.PRX を ms0:/SEPLUGINS/PLUGINS.TXT に
                 自動で登録し、オフにすると登録を解除します。手作業での
                 編集は不要です。
                 自動起動がオンのとき：Lumoraを終了するとXMBに戻ります。
                 Lumoraから起動したPSP／PS1ゲームを終了すると、Lumoraに
                 戻ります。XMBの起動中にLボタンを押し続けると、自動起動を
                 1回だけスキップできます。

ゲーム中：
  ✕ ◯ □ △        エミュレートする機種のB A Y Xボタン
  SELECT + START ポーズメニュー：ステートセーブ／ロード（10スロット）、
                 画面比率、フィルター、リセット、Lumoraに戻る
  HOME           Lumoraを終了（バッテリーバックアップのデータを保存）

セーブデータ: LUMORA/SAVES/<機種>/   ログ: LUMORA/lumora.log


LUMORA SYNC（Mac／Windows／Linux）
----------------------------------
「Lumora Sync」フォルダ：カバー画像・ゲーム情報・紹介文をメモリースティックに
転送し、ドラッグ＆ドロップでゲームを振り分け、Lumoraをインストールし、
セーブデータをバックアップします。PSPで紹介文を検索するための検索用ファイルも
作成します。Python 3が必要です（https://www.python.org）。
Macでは、必要に応じてLumora Syncが初回起動時に自動でダウンロードします（約22 MB）。
「問題を報告」を使うと、希望した場合にのみ、Lumoraのログと設定だけを送信します
（ユーザー名とドライブ名は削除され、画像やゲームは送りません）。

  macOS：  「Lumora Sync」フォルダ内の「Lumora Sync.app」をダブルクリック
           （Appleの公証済み。終了はDockのアイコンから）
  Windows：「Lumora Sync」フォルダ内の「Lumora Sync.bat」をダブルクリック
           （Pythonがない場合はpython.orgのダウンロードページが開きます。
           「WindowsによってPCが保護されました」と表示されたら、
           「詳細情報」→「実行」を選んでください）
  Linux：  python3 "Lumora Sync/lumora_sync_gui.py"

画面はブラウザで開き、このコンピュータからのみアクセスできます。
表示言語：ドイツ語・英語・スペイン語・フランス語・日本語（左上で切り替え）。


ライセンス
----------
「LIZENZEN」フォルダ（ライセンス）を参照してください。Lumora本体はMITライセンス、
各エミュレータコアはそれぞれ独自のライセンス（GPL-2.0、zlib、または非商用）です。

重要：SNESコア（Snes9x 2005）とセガコア（PicoDrive）は、非商用でのみ再配布
できます。そのため、このパッケージを販売することはできません。

完全なソースコード（ここで使用しているバージョンのエミュレータコアをすべて
含む）は、プロジェクトページで lumora-@VERSION@-source.tar.gz として
入手できます。

PlayStation、PSP、Nintendo、Game Boy、SNES、SEGA、Mega Drive、Neo Geo、
PC Engine、WonderSwan、Atari Lynxは、それぞれの権利者の商標です。Lumoraは
これらの企業とは一切関係ありません。
