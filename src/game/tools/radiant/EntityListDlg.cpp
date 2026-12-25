/*
===========================================================================

Doom 3 GPL Source Code
Copyright (C) 1999-2011 id Software LLC, a ZeniMax Media company. 

This file is part of the Doom 3 GPL Source Code (?Doom 3 Source Code?).  

Doom 3 Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

#include "../../idlib/precompiled.h"
#pragma hdrstop

#include "qe3.h"
#include "Radiant.h"
#include "EntityListDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

CEntityListDlg g_EntityListDlg;
/////////////////////////////////////////////////////////////////////////////
// CEntityListDlg dialog

void CEntityListDlg::ShowDialog() {
	if (g_EntityListDlg.GetSafeHwnd() == NULL) {
		g_EntityListDlg.Create(IDD_DLG_ENTITYLIST);
	} 
	g_EntityListDlg.UpdateList();
	g_EntityListDlg.ShowWindow(SW_SHOW);

}

CEntityListDlg::CEntityListDlg(CWnd* pParent /*=NULL*/)
	: CDialog(CEntityListDlg::IDD, pParent)
{
	//{{AFX_DATA_INIT(CEntityListDlg)
	//}}AFX_DATA_INIT
}


void CEntityListDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	//{{AFX_DATA_MAP(CEntityListDlg)
	DDX_Control(pDX, IDC_LIST_ENTITY, m_lstEntity);
	//}}AFX_DATA_MAP
	DDX_Control(pDX, IDC_LIST_ENTITIES, listEntities);
}

BEGIN_MESSAGE_MAP(CEntityListDlg, CDialog)
	//{{AFX_MSG_MAP(CEntityListDlg)
	ON_BN_CLICKED(IDC_SELECT, OnSelect)
	ON_WM_CLOSE()
	ON_WM_DESTROY()
	//}}AFX_MSG_MAP
	ON_LBN_SELCHANGE(IDC_LIST_ENTITIES, OnLbnSelchangeListEntities)
	ON_LBN_DBLCLK(IDC_LIST_ENTITIES, OnLbnDblclkListEntities)
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CEntityListDlg message handlers

void CEntityListDlg::OnSelect() 
{
	int index = listEntities.GetCurSel();
	if (index != LB_ERR) {
		entity_t *ent = reinterpret_cast<entity_t*>(listEntities.GetItemDataPtr(index));
		if (ent) {
			Select_Deselect();
			Select_Brush (ent->brushes.onext);
		}
	}
  Sys_UpdateWindows(W_ALL);
}

void CEntityListDlg::UpdateList() {
	listEntities.ResetContent();
	for (entity_t* pEntity=entities.next ; pEntity != &entities ; pEntity=pEntity->next) {
		int index = listEntities.AddString(pEntity->epairs.GetString("name"));
		if (index != LB_ERR) {
			listEntities.SetItemDataPtr(index, (void*)pEntity);
		}
	}
}

void CEntityListDlg::OnSysCommand(UINT nID,  LPARAM lParam) {
	if (nID == SC_CLOSE) {
		DestroyWindow();
	}
}

void CEntityListDlg::OnCancel() {
	DestroyWindow();
}

BOOL CEntityListDlg::OnInitDialog() 
{
	CDialog::OnInitDialog();
	
	UpdateList();

	CRect rct;
	m_lstEntity.GetClientRect(rct);
	m_lstEntity.InsertColumn(0, "Key", LVCFMT_LEFT, rct.Width() / 2);
	m_lstEntity.InsertColumn(1, "Value", LVCFMT_LEFT, rct.Width() / 2);
	m_lstEntity.DeleteColumn(2);
	UpdateData(FALSE);
	
	return TRUE;  // return TRUE unless you set the focus to a control
	              // EXCEPTION: OCX Property Pages should return FALSE
}

void CEntityListDlg::OnClose() {
	DestroyWindow();
}

void CEntityListDlg::OnLbnSelchangeListEntities()
{
	int index = listEntities.GetCurSel();
	if (index != LB_ERR) {
		m_lstEntity.DeleteAllItems();
		entity_t* pEntity = reinterpret_cast<entity_t*>(listEntities.GetItemDataPtr(index));
	    if (pEntity) {
			int count = pEntity->epairs.GetNumKeyVals();
			for (int i = 0; i < count; i++) {
				int nParent = m_lstEntity.InsertItem(0, pEntity->epairs.GetKeyVal(i)->GetKey());
				m_lstEntity.SetItem(nParent, 1, LVIF_TEXT, pEntity->epairs.GetKeyVal(i)->GetValue(), 0, 0, 0, reinterpret_cast<DWORD>(pEntity));
			}
		}
	}
}

void CEntityListDlg::OnLbnDblclkListEntities()
{
  OnSelect();
}

/*
===============================================================================

	HUMANHEAD: static entities

	A func_static that nothing refers to and that has no special keys can become
	part of the world. The "inline" key tells dmap to do that.

===============================================================================
*/

extern CStaticEntityListDlg g_StaticEntityListDlg;

BEGIN_MESSAGE_MAP(CStaticEntityListDlg, CEntityListDlg)
	ON_BN_CLICKED(IDC_BTN_INLINE, OnInline)
	ON_BN_CLICKED(IDC_BTN_NOTINLINE, OnNotInline)
	ON_BN_CLICKED(IDC_BTN_RESETINLINES, OnResetInlines)
	ON_BN_CLICKED(IDC_BTN_AUTOINLINE, OnAutoInline)
END_MESSAGE_MAP()

void CStaticEntityListDlg::ShowDialog() {
	if (g_StaticEntityListDlg.GetSafeHwnd() == NULL) {
		g_StaticEntityListDlg.Create(IDD_DLG_STATICENTITYLIST);
	}
	g_StaticEntityListDlg.UpdateList();
	g_StaticEntityListDlg.ShowWindow(SW_SHOW);
}

void CStaticEntityListDlg::UpdateList() {
	// keys whose value may be the name of an entity without referring to it
	static const char *ignoreKeys[] = { "classname", "name", "model", NULL };

	int numStatic = 0;
	int numInline = 0;
	int numEligible = 0;
	int numBound = 0;
	int numReferenced = 0;
	int numSpecial = 0;
	int numHidden = 0;
	int numRunGui = 0;

	listEntities.ResetContent();
	for (entity_t *ent = entities.next; ent != &entities; ent = ent->next) {
		const char *name = ent->epairs.GetString("name");
		bool referenced = false;
		bool eligible = true;
		if (idStr::Icmp(ent->epairs.GetString("classname"), "func_static") == 0) {
			numStatic++;
			if (ent->epairs.GetFloat("shaderParm9") != 0.0f || ent->epairs.GetFloat("scale", "1") != 1.0f) {
				numSpecial++;
				eligible = false;
			}
			if (ent->epairs.GetInt("hide")) {
				numHidden++;
				eligible = false;
			}
			if (ent->epairs.GetInt("runGui")) {
				numRunGui++;
				eligible = false;
			}
			if (*ent->epairs.GetString("inline")) {
				if (ent->epairs.GetInt("inline")) {
					numInline++;
				}
				eligible = false;
			}
			if (*ent->epairs.GetString("bind") || *ent->epairs.GetString("target") || *ent->epairs.GetString("guitarget")) {
				numBound++;
				eligible = false;
			}
			for (entity_t *other = entities.next; other != &entities; other = other->next) {
				if (other == ent) {
					continue;
				}
				int count = other->epairs.GetNumKeyVals();
				for (int i = 0; i < count; i++) {
					const idKeyValue *kv = other->epairs.GetKeyVal(i);
					bool ignore = false;
					for (int j = 0; ignoreKeys[j]; j++) {
						if (kv->GetKey().Icmp(ignoreKeys[j]) == 0) {
							ignore = true;
							break;
						}
					}
					if (ignore) {
						continue;
					}
					if (idStr::Icmp(kv->GetValue(), name) == 0) {
						referenced = true;
						break;
					}
				}
			}
			if (referenced) {
				numReferenced++;
			}
			else if (eligible) {
				numEligible++;
				int index = listEntities.AddString(name);
				if (index != LB_ERR) {
					listEntities.SetItemDataPtr(index, (void*)ent);
				}
			}
		}
	}

	char text[128];
	idStr::snPrintf(text, sizeof(text), "Found %u func_static objects, %u are inlined, %u are eligible to be inlined.\n", numStatic, numInline, numEligible);
	RadiantPrint(text);
	idStr::snPrintf(text, sizeof(text), "      %u have bind/target, %u are referenced, %u have shaderParm9/scale set.\n", numBound, numReferenced, numSpecial);
	RadiantPrint(text);
	idStr::snPrintf(text, sizeof(text), "      %u are hidden, %u are runGui.\n", numHidden, numRunGui);
	RadiantPrint(text);
}

void CStaticEntityListDlg::OnInline()
{
	int index = listEntities.GetCurSel();
	if (index != LB_ERR) {
		entity_t *ent = reinterpret_cast<entity_t*>(listEntities.GetItemDataPtr(index));
		const char *name = ent->epairs.GetString("name");
		if (ent) {
			if (ent->epairs.GetFloat("shaderParm9") == 0.0f && ent->epairs.GetFloat("scale", "1") == 1.0f) {
				ent->epairs.Set("inline", "1");
				ent->epairs.Delete("neverInline");
				listEntities.DeleteString(index);
				listEntities.SetCurSel(index);
			}
			else {
				g_pParentWnd->MessageBox("This func_static has either shaderParm9 or scale set to something other than the default.  Refusing to inline.", "error", MB_OK);
				return;
			}
		}
	}
	OnLbnSelchangeListEntities();
}

void CStaticEntityListDlg::OnNotInline()
{
	int index = listEntities.GetCurSel();
	if (index != LB_ERR) {
		entity_t *ent = reinterpret_cast<entity_t*>(listEntities.GetItemDataPtr(index));
		if (ent) {
			ent->epairs.Set("inline", "0");
			listEntities.DeleteString(index);
			listEntities.SetCurSel(index);
		}
	}
	OnLbnSelchangeListEntities();
}

void CStaticEntityListDlg::OnResetInlines()
{
	if (g_pParentWnd->MessageBox("This will clear the inline field on ALL func_statics in the map.  Continue?", "warning", MB_OKCANCEL) != IDCANCEL) {
		for (entity_t *ent = entities.next; ent != &entities; ent = ent->next) {
			const char *name = ent->epairs.GetString("name");
			const char *classname = ent->epairs.GetString("classname", NULL);
			if (idStr::Icmp(classname, "func_static") == 0) {
				ent->epairs.Delete("inline");
			}
		}
		UpdateList();
	}
}

void CStaticEntityListDlg::OnAutoInline()
{
	static const char *ignoreKeys[] = { "classname", "name", "model", NULL };

	for (entity_t *ent = entities.next; ent != &entities; ent = ent->next) {
		const char *name = ent->epairs.GetString("name");
		bool referenced = false;
		const char *classname = ent->epairs.GetString("classname", NULL);
		if (idStr::Icmp(classname, "func_static") == 0) {
			if (idStr::Icmpn(name, "func_static_", 12) == 0) {
				if (!ent->epairs.GetInt("neverInline") && !ent->epairs.GetInt("hide") && !ent->epairs.GetInt("runGui")) {
					if (!*ent->epairs.GetString("bind") && !*ent->epairs.GetString("target") && !*ent->epairs.GetString("guitarget")) {
						for (entity_t *other = entities.next; other != &entities; other = other->next) {
							int count = other->epairs.GetNumKeyVals();
							for (int i = 0; i < count; i++) {
								const idKeyValue *kv = other->epairs.GetKeyVal(i);
								bool ignore = false;
								for (int j = 0; ignoreKeys[j]; j++) {
									if (kv->GetKey().Icmp(ignoreKeys[j]) == 0) {
										ignore = true;
										break;
									}
								}
								if (ignore) {
									continue;
								}
								if (idStr::Icmp(kv->GetValue(), name) == 0) {
									referenced = true;
									break;
								}
							}
						}
						if (!referenced && ent->epairs.GetFloat("shaderParm9") == 0.0f && ent->epairs.GetFloat("scale", "1") == 1.0f) {
							ent->epairs.Set("inline", "1");
						}
					}
				}
			}
		}
	}
	UpdateList();
	Sys_UpdateWindows(W_ALL);
}
// HUMANHEAD END

CStaticEntityListDlg g_StaticEntityListDlg;
