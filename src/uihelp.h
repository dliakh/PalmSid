#ifndef PS_UIHELP_H
#define PS_UIHELP_H

#include "app.h"

void *PSObject(FormType *formP, UInt16 objectID);
void PSSetCategoryTriggerLabel(FormType *formP, UInt16 triggerID, UInt16 category,
    Char *nameP);
void PSReadField(FieldType *fieldP, Char *buffer, UInt16 bufferCap);
void PSSetField(FieldType *fieldP, const Char *text, UInt16 bufferCap);
void PSShowError(Err err);
void PSUpdateBodyScrollBar(FieldType *bodyP, ScrollBarPtr barP);

#endif
