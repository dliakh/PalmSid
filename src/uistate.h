#ifndef PS_UISTATE_H
#define PS_UISTATE_H

#include "app.h"

extern Char gTitle[PS_TITLE_MAX + 2];
extern Char gBody[PS_BODY_MAX + 1];
extern Char gNewTitle[PS_TITLE_MAX + 2];
extern Char gNewBody[PS_BODY_MAX + 1];
extern Char gCountText[24];
extern Char gLinkTargets[PS_MAX_LINKS][PS_TITLE_MAX + 1];
extern Char *gLinkChoices[PS_MAX_LINKS];
extern UInt16 gLinkCount;
extern UInt16 gCurrentIndex;
extern Boolean gCurrentValid;
extern Boolean gNoteFresh;
extern Char gNoteFreshTitle[PS_TITLE_MAX + 2];
extern Char **gListChoices;
extern Char *gListTitles;
extern UInt16 *gListIndices;
extern UInt16 gListCount;
extern Int16 gMainTopItem;
extern Boolean gMainHasSelection;
extern UInt16 gMainSelectedIndex;
extern UInt16 gMainCategory;
extern UInt16 gNoteCategory;
extern Char gMainCategoryName[dmCategoryLength];
extern Char gNoteCategoryName[dmCategoryLength];
extern Boolean gRestoreCursor;
extern UInt16 gRestoreTitleCursor;
extern UInt16 gRestoreBodyCursor;
extern UInt16 gRestoreFocusField;

void PSFreeList(void);
void PSResetMainState(void);

#endif
