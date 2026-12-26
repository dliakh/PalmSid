#include <PalmOS.h>
#include "uistate.h"

Char gTitle[PS_TITLE_MAX + 2];
Char gBody[PS_BODY_MAX + 1];
Char gNewTitle[PS_TITLE_MAX + 2];
Char gNewBody[PS_BODY_MAX + 1];
Char gCountText[24];
Char gLinkTargets[PS_MAX_LINKS][PS_TITLE_MAX + 1];
Char *gLinkChoices[PS_MAX_LINKS];
UInt16 gLinkCount;
UInt16 gCurrentIndex;
Boolean gCurrentValid;
Boolean gNoteFresh = false;
Char gNoteFreshTitle[PS_TITLE_MAX + 2];
Char **gListChoices;
Char *gListTitles;
UInt16 *gListIndices;
UInt16 gListCount;
Int16 gMainTopItem;
Boolean gMainHasSelection;
UInt16 gMainSelectedIndex;
UInt16 gMainCategory = dmAllCategories;
UInt16 gNoteCategory = dmUnfiledCategory;
Char gMainCategoryName[dmCategoryLength];
Char gNoteCategoryName[dmCategoryLength];
Boolean gRestoreCursor = false;
UInt16 gRestoreTitleCursor;
UInt16 gRestoreBodyCursor;
UInt16 gRestoreFocusField;

void PSFreeList(void)
{
    if (gListChoices != NULL) {
        MemPtrFree(gListChoices);
        gListChoices = NULL;
    }
    if (gListIndices != NULL) {
        MemPtrFree(gListIndices);
        gListIndices = NULL;
    }
    if (gListTitles != NULL) {
        MemPtrFree(gListTitles);
        gListTitles = NULL;
    }
    gListCount = 0;
}

void PSResetMainState(void)
{
    gMainTopItem = 0;
    gMainHasSelection = false;
    gMainSelectedIndex = 0;
}
