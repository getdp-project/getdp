// GetDP - Copyright (C) 1997-2026 P. Dular and C. Geuzaine, University of Liege
//
// See the LICENSE.txt file for license information. Please report all
// issues on https://gitlab.onelab.info/getdp/getdp/issues.

#ifndef GET_ELEMENT_SOURCE_H
#define GET_ELEMENT_SOURCE_H

#include "ProData.h"

void Get_ResetElementSource();
void Get_InitElementSource(struct Element *Element, int InIndex);
int Get_NextElementSource(struct Element *ElementSource);
int Get_ElementSourcePosition();
int Get_NbrElementSource();

// A loop on the elements of a source (Get_InitElementSource...) inside that of
// another one: has its own element, and gives back the element of the source
// and the point of the source of the outer loop at the end of the scope
class ElementSourceScope {
private:
  struct Element *_element, *_elementSource, *_currentElementSource;
  int _supportIndex;
  double _us, _vs, _ws, _xs, _ys, _zs;

public:
  ElementSourceScope(struct Element *Element);
  ~ElementSourceScope();
  ElementSourceScope(const ElementSourceScope &) = delete;
  ElementSourceScope &operator=(const ElementSourceScope &) = delete;
};

int Get_InitElementTrace(struct Element *Element, int InIndex);
int Get_NextElementTrace(struct Element *ElementTrace);
void Free_ElementTraceSearch();

#endif
