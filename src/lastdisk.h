#ifndef LASTDISK_H_INCLUDED
#define LASTDISK_H_INCLUDED

/****************************************************************************
 * 前回のディスクイメージと、最近使ったディスクイメージファイルの記憶
 *
 *      設定ファイルと同じディレクトリの LASTDISK.ini (UNIX は lastdisk.rc) に
 *      保存する。 -noconfig 指定時は、読み込みも保存もしない。
 ****************************************************************************/

#define LASTDISK_RECENT_MAX		(5)

/* 起動時に config_init() から呼ぶ。
 * restore が真なら、前回のディスクを config_image にセットする。
 * リードオンリーだったドライブは readonly[] を真にする */
void		lastdisk_init(int restore, int readonly[2]);

/* ディスクイメージファイルを開いた時に呼ぶ (最近使ったファイルに追加) */
void		lastdisk_opened(const char *filename);

/* 現在のドライブの状態を保存する */
void		lastdisk_save(void);

/* 最近使ったファイル (0 が最新)。 なければ NULL */
const char	*lastdisk_recent(int index);

/* 表示用に、ファイル名部分だけを取り出す */
void		lastdisk_display_name(const char *filename, char *buf, int size);

#endif /* LASTDISK_H_INCLUDED */
