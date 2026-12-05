#pragma once
#include <windows.h>
typedef struct App App;
int hop_file(App *, int command, const WCHAR *path);
const WCHAR *hop_error(App *);
unsigned hop_pages(App *);
unsigned hop_sections(App *);
unsigned hop_paragraphs(App *, unsigned section);
const WCHAR *hop_text(App *, unsigned section, unsigned paragraph);
int hop_replace(App *, unsigned section, unsigned paragraph, const WCHAR *text);
int hop_history(App *, int redo);
int hop_format(App *, unsigned section, unsigned paragraph, unsigned start, unsigned end, const char *json);
const BYTE *hop_bitmap(App *, unsigned page, unsigned max_side, int *width, int *height);
unsigned hop_targets(App *, unsigned section, unsigned paragraph);
const WCHAR *hop_target_label(App *, unsigned index);
void hop_select_target(App *, unsigned index);
int hop_table(App *, unsigned section, unsigned paragraph, unsigned offset, unsigned short rows,
              unsigned short cols, unsigned *host);
int hop_picture(App *, unsigned section, unsigned paragraph, unsigned offset, const WCHAR *path);
typedef struct {
    unsigned section, paragraph, cell, utf16;
} HopCaret;
int hop_hit(App *, unsigned page, double x, double y, HopCaret *);
int hop_smoke(App *);
int hop_unlock(App *, const WCHAR *path, const WCHAR *password);
typedef struct {
    unsigned width, height;
    int shape, editable, removable;
} HopObjectInfo;
int hop_objects(App *, unsigned section, unsigned paragraph);
const WCHAR *hop_object_label(App *, unsigned index);
const WCHAR *hop_object_info(App *, unsigned index, HopObjectInfo *);
int hop_object_change(App *, unsigned index, unsigned section, unsigned paragraph, unsigned start,
                      unsigned end, const WCHAR *text, unsigned width, unsigned height, int remove);
typedef struct {
    unsigned section, paragraph, cell, page, start, end;
} HopMatch;
int hop_find(App *, const WCHAR *query, int case_sensitive, unsigned ordinal, HopMatch *);
int hop_replace_all(App *, const WCHAR *query, const WCHAR *replacement, int case_sensitive);
