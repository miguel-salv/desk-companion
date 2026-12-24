#include "more.h"
#include "pages.h"

static void create(Brain &b, lv_obj_t *page, lv_obj_t *) { more_create(b, page); }
static void update(Brain &b) { more_update(b); }
const Page more_page = {create, update};
