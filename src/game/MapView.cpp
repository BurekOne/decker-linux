//////////////////////////////////////////////////////////////////////
//Decker - A Cyberspace RPG
//Copyright (C) 2001  Shawn Overcash
//
//This program is free software; you can redistribute it and/or
//modify it under the terms of the GNU General Public License
//as published by the Free Software Foundation; either version 2
//of the License, or (at your option) any later version.
//
//This program is distributed in the hope that it will be useful,
//but WITHOUT ANY WARRANTY; without even the implied warranty of
//MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//GNU General Public License for more details.
//
//You should have received a copy of the GNU General Public License
//along with this program; if not, write to the Free Software
//Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//////////////////////////////////////////////////////////////////////

// MapView.cpp: implementation of the CMapView class.
//
//////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include "Decker.h"
#include "MapView.h"
#include "Character.h"
#include "System.h"
#include "Area.h"
#include "Node.h"
#include "MatrixView.h"
#include "Global.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

extern CPoint g_ptDirCoord[4];

// The character data
extern CCharacter *g_pChar;

IMPLEMENT_DYNCREATE(CMapView, CView)

#define MAGENTA RGB(255,0,255)

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CMapView::CMapView()
{
	m_nZoomMode = 0;
	m_nGridSize = 16;
	m_nSkew = 0;
	m_ptOrigin = CPoint(0,0);
	m_bDragging = FALSE;
	m_bDragged = FALSE;
	m_ilNodesLarge.Create(IDB_NODE_IL_32,32,0,BLACK);
	m_ilNodesSmall.Create(IDB_NODE_IL_16,16,0,BLACK);
	m_ilSpecialNodesLarge.Create(IDB_IL_SPECIAL_NODES_32,32,0,BLACK);
	m_ilSpecialNodesSmall.Create(IDB_IL_SPECIAL_NODES_16,16,0,BLACK);
	m_ilNodes3D.Create(IDB_NODE_IL_3D,32,0,MAGENTA);
	m_ilSpecialNodes3D.Create(IDB_IL_SPECIAL_NODES_3D,32,0,MAGENTA);
	m_ilExits3D.Create(IDB_MAP_EXITS_3D,32,0,MAGENTA);
}

CMapView::~CMapView()
{
}

BEGIN_MESSAGE_MAP(CMapView, CView)
	//{{AFX_MSG_MAP(CMapView)
	ON_WM_CREATE()
	ON_WM_LBUTTONDOWN()
	ON_WM_MOUSEMOVE()
	ON_WM_LBUTTONUP()
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

int CMapView::OnCreate(LPCREATESTRUCT lpCreateStruct) 
{
	if (CView::OnCreate(lpCreateStruct) == -1)
		return -1;

	ScrollToCurrentNode();

	return 0;
}

// Top-left corner of a grid cell in client coordinates
CPoint CMapView::CellPos(int x, int y)
{
	return CPoint(m_ptOrigin.x + x*m_nGridSize - y*m_nSkew, m_ptOrigin.y + y*m_nGridSize);
}

void CMapView::OnDraw(CDC* pDC) 
{
	POSITION p;
	CNode *pNode;
	CImageList *pImageList;
	CImageList *pSpecialImageList;
	int iCenterOffset = m_nGridSize/2;
	int nDir;
	CRect rcClient;
	CArea *pArea = g_pChar->m_pCurrentNode->m_pParentArea;

	GetClientRect(&rcClient);

	// Black out the background
	pDC->FillSolidRect(&rcClient,BLACK);

	switch (m_nZoomMode)
	{
	case 0:
		pImageList = &m_ilNodesSmall;
		pSpecialImageList = &m_ilSpecialNodesSmall;
		break;
	case 1:
		pImageList = &m_ilNodesLarge;
		pSpecialImageList = &m_ilSpecialNodesLarge;
		break;
	default:
		pImageList = &m_ilNodes3D;
		pSpecialImageList = &m_ilSpecialNodes3D;
		break;
	}

	// Draw row by row, so 3D sprites overlap properly
	for (int nRow = 0; nRow < pArea->m_nSizeY; nRow++)
	{
		// First the connections
		p = pArea->m_olNodeList.GetHeadPosition();
		while (p!=NULL)
		{
			pNode = (CNode *)(pArea->m_olNodeList.GetNext(p));
			if (!pNode->m_bMapped) continue;

			for (nDir = 0; nDir < 4; nDir++)
			{
				if (pNode->m_pAdjNode[nDir]==NULL) continue;

				// Each node draws the half of the connection on its side
				// (and the half in the neighbouring cell, which may be unmapped)
				CPoint ptOther = pNode->m_ptLocation + g_ptDirCoord[nDir];
				if (m_nZoomMode == 2)
				{
					if (pNode->m_ptLocation.y == nRow)
					{
						m_ilExits3D.Draw(pDC, nDir, CellPos(pNode->m_ptLocation.x, pNode->m_ptLocation.y), ILD_TRANSPARENT);
					}
					if (ptOther.y == nRow)
					{
						m_ilExits3D.Draw(pDC, OppDir(nDir), CellPos(ptOther.x, ptOther.y), ILD_TRANSPARENT);
					}
				}
				else if (pNode->m_ptLocation.y == nRow)
				{
					CPoint pt = CellPos(pNode->m_ptLocation.x, pNode->m_ptLocation.y);
					int x = pt.x + iCenterOffset;
					int y = pt.y + iCenterOffset;
					switch (nDir)
					{
					case 0: // North
						pDC->FillSolidRect(x-2,y-m_nGridSize,4,m_nGridSize,BLUE);
						pDC->FillSolidRect(x-1,y-m_nGridSize,2,m_nGridSize,DK_AQUA);
						break;
					case 1: // East
						pDC->FillSolidRect(x,y-2,m_nGridSize,4,BLUE);
						pDC->FillSolidRect(x,y-1,m_nGridSize,2,DK_AQUA);
						break;
					case 2: // South
						pDC->FillSolidRect(x-2,y,4,m_nGridSize,BLUE);
						pDC->FillSolidRect(x-1,y,2,m_nGridSize,DK_AQUA);
						break;
					case 3: // West
						pDC->FillSolidRect(x-m_nGridSize,y-2,m_nGridSize,4,BLUE);
						pDC->FillSolidRect(x-m_nGridSize,y-1,m_nGridSize,2,DK_AQUA);
						break;
					}
				}
			}
		}

		// Then the nodes of this row
		p = pArea->m_olNodeList.GetHeadPosition();
		while (p!=NULL)
		{
			pNode = (CNode *)(pArea->m_olNodeList.GetNext(p));
			if (!pNode->m_bMapped || pNode->m_ptLocation.y != nRow) continue;

			CPoint ptPoint = CellPos(pNode->m_ptLocation.x, pNode->m_ptLocation.y);

			if (pNode->m_nSpecialImage == -1) //FSO 6-20-01
			{
				pImageList->Draw(pDC, pNode->m_nType, ptPoint, m_nZoomMode == 2 ? ILD_TRANSPARENT : ILD_NORMAL);
			}
			else
			{
				pSpecialImageList->Draw(pDC, pNode->m_nSpecialImage, ptPoint, m_nZoomMode == 2 ? ILD_TRANSPARENT : ILD_NORMAL);
			}

			// Draw the cursor
			if (pNode == g_pChar->m_pCurrentNode)
			{
				if (m_nZoomMode == 2)
				{
					m_ilExits3D.Draw(pDC, 4, ptPoint, ILD_TRANSPARENT);
				}
				else
				{
					int x = ptPoint.x + iCenterOffset;
					int y = ptPoint.y + iCenterOffset;
					pDC->SelectStockObject(WHITE_PEN);
					pDC->MoveTo(x, y-3);
					pDC->LineTo(x, y+4);
					pDC->MoveTo(x-3, y);
					pDC->LineTo(x+4, y);
				}
			}
		}
	}
}

void CMapView::RedoSize()
{
	// LINUX: the map has no scroll bars any more; nothing to size
}

void CMapView::CenterOn(CNode *pNode)
{
	CRect rcClient;
	GetClientRect(&rcClient);

	int x = pNode->m_ptLocation.x*m_nGridSize - pNode->m_ptLocation.y*m_nSkew + m_nGridSize/2;
	int y = pNode->m_ptLocation.y*m_nGridSize + m_nGridSize/2;

	m_ptOrigin.x = rcClient.Width()/2 - x;
	m_ptOrigin.y = rcClient.Height()/2 - y;
}

void CMapView::ScrollToCurrentNode()
{
	CenterOn(g_pChar->m_pCurrentNode);
	Invalidate();
}

void CMapView::DoMove()
{
	ScrollToCurrentNode();
	RedrawWindow();
}

void CMapView::DoZoom()
{
	// Cycle small -> large -> 3D
	m_nZoomMode = (m_nZoomMode + 1) % 3;
	m_nGridSize = (m_nZoomMode == 0) ? 16 : 32;
	m_nSkew = (m_nZoomMode == 2) ? 9 : 0;

	ScrollToCurrentNode();
	RedrawWindow();
}

void CMapView::OnLButtonDown(UINT nFlags, CPoint point)
{
	m_bDragging = TRUE;
	m_bDragged = FALSE;
	m_ptDrag = point;
	SetCapture();
}

void CMapView::OnMouseMove(UINT nFlags, CPoint point)
{
	if (!m_bDragging) return;

	CPoint ptDelta = point - m_ptDrag;
	if (!m_bDragged && (abs(ptDelta.x) + abs(ptDelta.y) < 3)) return;

	m_bDragged = TRUE;
	m_ptOrigin += ptDelta;
	m_ptDrag = point;
	RedrawWindow();
}

void CMapView::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (!m_bDragging) return;
	m_bDragging = FALSE;
	ReleaseCapture();

	if (m_bDragged) return;

	// A click on a node centers the map on it
	CArea *pArea = g_pChar->m_pCurrentNode->m_pParentArea;
	POSITION p = pArea->m_olNodeList.GetHeadPosition();
	while (p!=NULL)
	{
		CNode *pNode = (CNode *)(pArea->m_olNodeList.GetNext(p));
		if (!pNode->m_bMapped) continue;

		CPoint pt = CellPos(pNode->m_ptLocation.x, pNode->m_ptLocation.y);
		if (CRect(pt.x, pt.y, pt.x + m_nGridSize, pt.y + m_nGridSize).PtInRect(point))
		{
			CenterOn(pNode);
			RedrawWindow();
			return;
		}
	}
}
