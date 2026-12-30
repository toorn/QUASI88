/***********************************************************************
 *
 * 前回のディスクイメージと、最近使ったディスクイメージファイルの記憶
 *
 *  LASTDISK.ini の書式 (イメージ番号は 1 から)
 *      drive1 <image> <RW|RO> <filename>
 *      drive2 <image> <RW|RO> <filename>
 *      recent <filename>
 *
 ************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "quasi88.h"
#include "lastdisk.h"

#include "drive.h"
#include "file-op.h"
#include "fname.h"
#include "getconf.h"


#ifdef _WIN32
#define LASTDISK_FILENAME	"LASTDISK.ini"
#else
#define LASTDISK_FILENAME	"lastdisk.rc"
#endif

static int enable = FALSE;				/* 真なら、読み込み・保存を行う */
static int restore_failed = FALSE;		/* 前回のファイルが見つからなかった */

static struct {
	char	path[QUASI88_MAX_FILENAME];
	int		img;
	int		ro;
} last[2];

static char recent[LASTDISK_RECENT_MAX][QUASI88_MAX_FILENAME];


static int get_save_filename(char *buf, int size)
{
	const char *dir = osd_dir_gcfg();

	return (dir && osd_path_join(dir, LASTDISK_FILENAME, buf, size));
}

/* 作業ディレクトリが変わっても開けるように、絶対パスにする */
static int get_full_path(const char *filename, char *buf, int size)
{
#ifndef _WIN32
	char wk[OSD_MAX_FILENAME];
	const char *cwd = osd_dir_cwd();

	if (filename[0] != '/' && cwd) {
		if (osd_path_join(cwd, filename, wk, sizeof(wk)) == FALSE) {
			return FALSE;
		}
		return osd_path_normalize(wk, buf, size);
	}
#endif
	return osd_path_normalize(filename, buf, size);
}

static void parse_drive(int drv, char *s)
{
	char *end;
	long img = strtol(s, &end, 10);

	if (end == s || img < 1 || img > MAX_NR_IMAGE ||
		(strncmp(end, " RW ", 4) != 0 && strncmp(end, " RO ", 4) != 0) ||
		end[4] == '\0') {
		return;
	}
	strncpy(last[drv].path, end + 4, QUASI88_MAX_FILENAME - 1);
	last[drv].img = (int)img;
	last[drv].ro  = (end[2] == 'O') ? TRUE : FALSE;
}

static void load_file(void)
{
	char fname[OSD_MAX_FILENAME];
	char line[QUASI88_MAX_FILENAME + 32];
	OSD_FILE *fp;
	int nr_recent = 0;

	if (get_save_filename(fname, sizeof(fname)) == FALSE) {
		return;
	}
	fp = osd_fopen(FTYPE_CFG, fname, "r");
	if (fp == NULL) {
		return;
	}

	while (osd_fgets(line, sizeof(line), fp)) {
		line[strcspn(line, "\r\n")] = '\0';

		if (strncmp(line, "drive1 ", 7) == 0) {
			parse_drive(DRIVE_1, &line[7]);
		} else if (strncmp(line, "drive2 ", 7) == 0) {
			parse_drive(DRIVE_2, &line[7]);
		} else if (strncmp(line, "recent ", 7) == 0 &&
				   line[7] && nr_recent < LASTDISK_RECENT_MAX) {
			strncpy(recent[nr_recent], &line[7], QUASI88_MAX_FILENAME - 1);
			nr_recent++;
		}
	}
	osd_fclose(fp);
}


void lastdisk_init(int restore, int readonly[2])
{
	int drv;

	enable = TRUE;
	restore_failed = FALSE;
	memset(last, 0, sizeof(last));
	memset(recent, 0, sizeof(recent));

	load_file();

	if (restore == FALSE) {
		return;
	}

	for (drv = 0; drv < 2; drv++) {
		if (last[drv].path[0] == '\0') {
			continue;
		}
		if (osd_file_stat(last[drv].path) != FILE_STAT_FILE) {
			restore_failed = TRUE;
			continue;
		}
		config_image.d[drv] = (char *)malloc(strlen(last[drv].path) + 1);
		if (config_image.d[drv]) {
			strcpy(config_image.d[drv], last[drv].path);
			config_image.n[drv] = last[drv].img;
			readonly[drv] = last[drv].ro;
		}
	}
}


void lastdisk_opened(const char *filename)
{
	char path[QUASI88_MAX_FILENAME];
	int i;

	if (enable == FALSE || filename[0] == '\0' ||
		get_full_path(filename, path, sizeof(path)) == FALSE) {
		return;
	}

	restore_failed = FALSE;

	/* すでにあれば先頭に移動、なければ先頭に追加 */
	for (i = 0; i < LASTDISK_RECENT_MAX - 1; i++) {
		if (recent[i][0] == '\0' || strcmp(recent[i], path) == 0) {
			break;
		}
	}
	memmove(recent[1], recent[0], (size_t)i * sizeof(recent[0]));
	strcpy(recent[0], path);
}


void lastdisk_save(void)
{
	char fname[OSD_MAX_FILENAME];
	char line[QUASI88_MAX_FILENAME + 32];
	OSD_FILE *fp;
	int i, drv;

	if (enable == FALSE) {
		return;
	}

	/* 前回のファイルが見つからず、何もセットしていないなら、記憶を残す
	   (外付けドライブを接続し忘れた場合など) */
	if (restore_failed == FALSE ||
		disk_image_exist(DRIVE_1) || disk_image_exist(DRIVE_2)) {

		for (drv = 0; drv < 2; drv++) {
			last[drv].path[0] = '\0';
			if (disk_image_exist(drv) &&
				drive_check_empty(drv) == FALSE &&
				get_full_path(file_disk[drv], last[drv].path,
							  sizeof(last[drv].path))) {
				last[drv].img = disk_image_selected(drv) + 1;
				last[drv].ro  = readonly_disk[drv];
			}
		}
	}

	if (get_save_filename(fname, sizeof(fname)) == FALSE) {
		return;
	}
	fp = osd_fopen(FTYPE_CFG, fname, "w");
	if (fp == NULL) {
		return;
	}
	for (drv = 0; drv < 2; drv++) {
		if (last[drv].path[0]) {
			sprintf(line, "drive%d %d %s ",
					drv + 1, last[drv].img, (last[drv].ro) ? "RO" : "RW");
			osd_fputs(line, fp);
			osd_fputs(last[drv].path, fp);
			osd_fputs("\n", fp);
		}
	}
	for (i = 0; i < LASTDISK_RECENT_MAX; i++) {
		if (recent[i][0]) {
			osd_fputs("recent ", fp);
			osd_fputs(recent[i], fp);
			osd_fputs("\n", fp);
		}
	}
	osd_fclose(fp);
}


const char *lastdisk_recent(int index)
{
	if (index < 0 || index >= LASTDISK_RECENT_MAX || recent[index][0] == '\0') {
		return NULL;
	}
	return recent[index];
}


void lastdisk_display_name(const char *filename, char *buf, int size)
{
#ifdef _WIN32
	/* 区切り文字と同じコードを 2 バイト目に含む文字があるので、
	   Windows の文字コードにあわせて 1 文字ずつ調べる */
	int is_japanese = (GetACP() == 932);
	const char *s = filename;
	int len = 0;

	while (*s) {
		int bytes = (IsDBCSLeadByte((BYTE)*s) && s[1]) ? 2 : 1;

		if (bytes == 1 && (*s == '\\' || *s == '/')) {
			len = 0;

		} else if (is_japanese || (bytes == 1 && (unsigned char)*s < 0x80)) {
			if (len + bytes < size) {
				memcpy(&buf[len], s, bytes);
				len += bytes;
			}

		} else {
			/* メニューのフォントは日本語のみ。日本語以外の Windows では、
			   ASCII 以外の文字が文字化けするので ? にする */
			if (len + 1 < size) {
				buf[len++] = '?';
			}
		}
		s += bytes;
	}
	buf[len] = '\0';

#else
	const char *s = strrchr(filename, '/');

	strncpy(buf, (s) ? s + 1 : filename, size - 1);
	buf[size - 1] = '\0';
#endif
}
