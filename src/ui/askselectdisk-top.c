/***********************************************************************
 * ディスク選択ウインドウ
 *
 *      1 - 9   … そのイメージを、対象ドライブにセットして閉じる
 *      0       … 対象ドライブを空にして閉じる
 *      TAB     … 対象ドライブの切替
 *      A - E   … 最近使ったファイルを、対象ドライブで開く
 *      ESC     … 何もせずに閉じる
 ************************************************************************/
#include <stdio.h>
#include <string.h>

#include "quasi88.h"
#include "drive.h"
#include "fname.h"
#include "keyboard.h"

#include "q8tk.h"
#include "menu-common.h"
#include "emu.h"
#include "event.h"
#include "file-op.h"
#include "lastdisk.h"
#include "statusbar.h"


#define IMAGE_WIDTH		(40)			/* イメージのリストの幅 */
#define RECENT_WIDTH	(28)			/* 最近使ったファイルのリストの幅 */
#define LIST_HEIGHT		(14)
#define BIG_LIST_MAX	(6)				/* この行数までは、大きく表示する */

#define FILE_NAME_LEN	(IMAGE_WIDTH - 7)
#define RECENT_NAME_LEN	(RECENT_WIDTH - 4)

static int			target;				/* 対象のドライブ */
static int			building;			/* 真なら、リスト生成中 */

static Q8tkWidget	*drive_label[2];
static Q8tkWidget	*file_label;
static Q8tkWidget	*image_list;

static int			recent_num;
static char			recent_file[LASTDISK_RECENT_MAX][QUASI88_MAX_FILENAME];


/*
 * 対象ドライブにセットできるイメージを持つドライブを返す。なければ -1
 * (対象ドライブにファイルがなければ、反対ドライブのファイルを使う)
 */
static int get_source_drive(void)
{
	if (disk_image_exist(target)) {
		return target;
	}
	if (disk_image_exist(target ^ 1)) {
		return target ^ 1;
	}
	return -1;
}

/* ドライブ drv に、ドライブ src のファイルの img 番目がセット済みなら真 */
static int is_image_in_drive(int drv, int src, int img)
{
	return (disk_image_exist(drv) &&
			disk_image_exist(drv) == disk_image_exist(src) &&
			drive_check_empty(drv) == FALSE &&
			disk_image_selected(drv) == img) ? TRUE : FALSE;
}

/***********************************************************************
 * 表示の更新
 ************************************************************************/
static void cb_image(UNUSED_WIDGET, void *p);

static void add_image_item(const char *label, int img)
{
	Q8tkWidget *item = q8tk_list_item_new_with_label(label, 0);
	q8tk_widget_show(item);
	q8tk_container_add(image_list, item);
	q8tk_signal_connect(item, "select", cb_image, INT2P(img));
}

static void update_widget(void)
{
	int i, save_code;
	int src = get_source_drive();
	int num = (src >= 0) ? disk_image_num(src) : 0;
	int select = 0;
	char name[FILE_NAME_LEN + 1];
	char wk[128];

	building = TRUE;

	/* 対象ドライブ */
	for (i = 0; i < 2; i++) {
		sprintf(wk, (i == target) ? " [Drive %d] " : "  Drive %d  ", i + 1);
		q8tk_label_set(drive_label[i], wk);
		q8tk_label_set_reverse(drive_label[i], (i == target) ? TRUE : FALSE);
	}

	/* ファイル名 */
	if (src >= 0) {
		save_code = q8tk_set_kanjicode(osd_kanji_code());
		lastdisk_display_name(file_disk[src], name, sizeof(name));
		sprintf(wk, " File: %s", name);
		q8tk_label_set(file_label, wk);
		q8tk_set_kanjicode(save_code);
	} else {
		q8tk_label_set(file_label, " File: (none)");
	}

	/* イメージのリスト */
	q8tk_listbox_clear_items(image_list, 0, -1);
	q8tk_listbox_set_big(image_list, (num + 1 <= BIG_LIST_MAX) ? TRUE : FALSE);

	add_image_item("  0  < EMPTY >", -1);

	save_code = q8tk_set_kanjicode(Q8TK_KANJI_SJIS);
	for (i = 0; i < num; i++) {
		int in1 = is_image_in_drive(DRIVE_1, src, i);
		int in2 = is_image_in_drive(DRIVE_2, src, i);

		sprintf(wk, "%3d  %-16.16s  %s  %s", i + 1,
				drive[src].image[i].name,
				(drive[src].image[i].protect) ? "RO" : "RW",
				(in1 && in2) ? "<Drive 1,2>" :
				(in1) ? "<Drive 1>" : (in2) ? "<Drive 2>" : "");
		add_image_item(wk, i);

		if (is_image_in_drive(target, src, i)) {
			select = i + 1;
		}
	}
	q8tk_set_kanjicode(save_code);

	q8tk_listbox_select_item(image_list, select);

	building = FALSE;
}

/***********************************************************************
 * 操作
 ************************************************************************/
static void cb_close(UNUSED_WIDGET, UNUSED_PARM)
{
	quasi88_exec();
}

static void set_image(int img)
{
	int src = get_source_drive();

	if (img < 0) {
		quasi88_disk_image_empty(target);

	} else {
		if (src < 0 || img >= disk_image_num(src)) {
			return;
		}
		if (src == target) {
			quasi88_disk_image_select(target, img);
		} else {
			quasi88_disk_insert_A_to_B(src, target, img);
		}
	}

	lastdisk_save();
	statusbar_image_name();
	quasi88_exec();
}

/* リストで選択 (img == -1 で <EMPTY>) */
static void cb_image(UNUSED_WIDGET, void *p)
{
	if (building == FALSE) {
		set_image(P2INT(p));
	}
}

/* 数字キー */
static void cb_digit(UNUSED_WIDGET, void *p)
{
	set_image(P2INT(p) - 1);
}

static void set_target(int drv)
{
	target = drv;
	update_widget();
	q8tk_widget_set_focus(image_list);
}

static void cb_drive(UNUSED_WIDGET, void *p)
{
	set_target(P2INT(p));
}

static void cb_toggle(UNUSED_WIDGET, UNUSED_PARM)
{
	set_target(target ^ 1);
}

static void cb_recent(UNUSED_WIDGET, void *p)
{
	int success;
	const char *filename;

	if (building || P2INT(p) >= recent_num) {
		return;
	}
	filename = recent_file[P2INT(p)];

	/* 開けないファイルのために、今のディスクを取り出すことがないように */
	if (osd_file_stat(filename) != FILE_STAT_FILE) {
		statusbar_message(STATUS_WARN, "Can't open disk image file !!",
						  "ディスクイメージが開けません !!");
		return;
	}

	if (get_source_drive() < 0) {
		success = quasi88_disk_insert_all(filename, FALSE);
	} else {
		success = quasi88_disk_insert(target, filename, 0, FALSE);
	}
	if (success == FALSE) {
		statusbar_message(STATUS_WARN, "Can't open disk image file !!",
						  "ディスクイメージが開けません !!");
	}

	lastdisk_save();
	statusbar_image_name();

	if (success && disk_image_num(target) == 1) {
		/* 選ぶ必要がない */
		quasi88_exec();
	} else {
		/* 続けてイメージを選んでもらう */
		set_target(target);
	}
}

/***********************************************************************
 * ウインドウ生成
 ************************************************************************/
/* キー操作のためだけの、表示しないボタン */
static void add_key(Q8tkWidget *accel, int key, Q8tkSignalFunc func, int parm)
{
	Q8tkWidget *b = q8tk_button_new();
	q8tk_signal_connect(b, "clicked", func, INT2P(parm));
	q8tk_accel_group_add(accel, key, b, "clicked");
}

static Q8tkWidget *add_list(Q8tkWidget *box, int width)
{
	Q8tkWidget *swin, *l;

	swin = q8tk_scrolled_window_new(NULL, NULL);
	q8tk_widget_show(swin);
	q8tk_scrolled_window_set_adj_size(swin, 2);
	q8tk_scrolled_window_set_policy(swin,
									Q8TK_POLICY_NEVER, Q8TK_POLICY_AUTOMATIC);
	q8tk_misc_set_size(swin, width + 3, LIST_HEIGHT + 2);
	q8tk_box_pack_start(box, swin);

	l = q8tk_listbox_new();
	q8tk_widget_show(l);
	q8tk_container_add(swin, l);
	return l;
}

void askselectdisk_top(void)
{
	Q8tkWidget *d, *a, *l, *b, *hbox, *vbox, *content;
	int i;

	/* ドライブ 1 が空でなければ、入れ替えることの多いドライブ 2 が対象 */
	target = (disk_image_exist(DRIVE_1) || disk_image_exist(DRIVE_2))
			 ? DRIVE_2 : DRIVE_1;

	d = q8tk_dialog_new();
	q8tk_dialog_set_style(d, -1, -1);
	q8tk_window_set_shadow_type(d, Q8TK_SHADOW_ETCHED_OUT);
	content = Q8TK_DIALOG(d)->content_area;

	a = q8tk_accel_group_new();
	q8tk_accel_group_attach(a, d);

	/* 対象ドライブ */
	hbox = q8tk_hbox_new();
	q8tk_widget_show(hbox);
	q8tk_box_pack_start(content, hbox);

	for (i = 0; i < 2; i++) {
		b = q8tk_button_new();
		q8tk_widget_show(b);
		q8tk_box_pack_start(hbox, b);
		q8tk_signal_connect(b, "clicked", cb_drive, INT2P(i));

		drive_label[i] = q8tk_label_new("");
		q8tk_widget_show(drive_label[i]);
		q8tk_container_add(b, drive_label[i]);
	}

	l = q8tk_label_new("  TAB: change drive");
	q8tk_widget_show(l);
	q8tk_misc_set_placement(l, 0, Q8TK_PLACEMENT_Y_CENTER);
	q8tk_box_pack_start(hbox, l);

	hbox = q8tk_hbox_new();
	q8tk_widget_show(hbox);
	q8tk_box_pack_start(content, hbox);

	/* イメージのリスト (左側) */
	vbox = q8tk_vbox_new();
	q8tk_widget_show(vbox);
	q8tk_box_pack_start(hbox, vbox);

	file_label = q8tk_label_new("");
	q8tk_widget_show(file_label);
	q8tk_box_pack_start(vbox, file_label);

	image_list = add_list(vbox, IMAGE_WIDTH);
	update_widget();

	/* 最近使ったファイル (右側) */
	for (recent_num = 0; recent_num < LASTDISK_RECENT_MAX; recent_num++) {
		const char *s = lastdisk_recent(recent_num);
		if (s == NULL) {
			break;
		}
		strcpy(recent_file[recent_num], s);
	}

	if (recent_num > 0) {
		Q8tkWidget *list;
		int save_code;

		vbox = q8tk_vbox_new();
		q8tk_widget_show(vbox);
		q8tk_box_pack_start(hbox, vbox);

		l = q8tk_label_new(" Recent files:");
		q8tk_widget_show(l);
		q8tk_box_pack_start(vbox, l);

		list = add_list(vbox, RECENT_WIDTH);

		save_code = q8tk_set_kanjicode(osd_kanji_code());
		for (i = 0; i < recent_num; i++) {
			char name[RECENT_NAME_LEN + 1];
			char wk[RECENT_WIDTH + 1];

			lastdisk_display_name(recent_file[i], name, sizeof(name));
			sprintf(wk, " %c  %s", 'A' + i, name);

			l = q8tk_list_item_new_with_label(wk, 0);
			q8tk_widget_show(l);
			q8tk_container_add(list, l);
			q8tk_signal_connect(l, "select", cb_recent, INT2P(i));

			add_key(a, 'A' + i, cb_recent, i);
			add_key(a, 'a' + i, cb_recent, i);
		}
		q8tk_set_kanjicode(save_code);

		/* 最初は、どれも選択していない状態にする */
		q8tk_listbox_select_item(list, -1);
	}

	/* キー操作 */
	for (i = 0; i <= 9; i++) {
		add_key(a, '0' + i, cb_digit, i);
	}
	add_key(a, Q8TK_KEY_TAB, cb_toggle, 0);
	for (i = 6; i <= 10; i++) {
		/* このウインドウを開くキーを、もう一度押しても閉じる */
		if (function_f[i] == FN_SELECT_DISK) {
			add_key(a, Q8TK_KEY_F6 + (i - 6), cb_close, 0);
		}
	}

	l = q8tk_button_new_with_label(" Cancel ");
	q8tk_widget_show(l);
	q8tk_signal_connect(l, "clicked", cb_close, NULL);
	q8tk_accel_group_add(a, Q8TK_KEY_ESC, l, "clicked");
	q8tk_box_pack_start(Q8TK_DIALOG(d)->action_area, l);

	q8tk_widget_show(d);
	q8tk_grab_add(d);

	q8tk_widget_set_focus(image_list);
}
