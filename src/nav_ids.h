#ifndef PS_NAV_IDS_H
#define PS_NAV_IDS_H

/* Explicit resource IDs for PilRC NAVIGATION resources, which only accept
 * constants. C modules receive these definitions through src/app.h. */

#define MainForm 1100
#define MainNoteList 1101
#define MainCategoryTrigger 1102
#define MainNewButton 1103
#define NoteForm 1104
#define NoteCategoryTrigger 1105
#define NoteTitleField 1106
#define NoteBodyField 1107
#define NoteDoneCommand 1108
#define NoteLinkButton 1109
#define NoteBackButton 1110
#define LinkForm 1111
#define LinkList 1112
#define LinkOpenButton 1113
#define LinkCancelButton 1114
#define InsertLinkForm 1115
#define InsertLinkList 1116
#define InsertLinkSelectButton 1117
#define InsertLinkCancelButton 1118
#define AboutForm 1119
#define AboutBadgeBitmap 1120
#define InsertLinkCategoryTrigger 1121

#define kFrmNavHeaderFlagsObjectFocusStartState 0x00000001
#define kFrmNavHeaderFlagsAppFocusStartState 0x00000002

#endif
