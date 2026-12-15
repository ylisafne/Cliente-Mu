//************************************************************************
//
// Decompiled by @myheart, @synth3r
// <https://forum.ragezone.com/members/2000236254.html>
//
//
// FILE: ShopList.cpp
//
//

#include "stdafx.h"
#ifdef KJH_ADD_INGAMESHOP_UI_SYSTEM
#include "ShopList.h"

#include "GameShop/ShopListManager/ShopScriptText.h"

#include <optional>
#include <string>
#include <vector>

CShopList::CShopList() // OK
{
    this->m_CategoryListPtr = new CShopCategoryList;
    this->m_PackageListPtr = new CShopPackageList;
    this->m_ProductListPtr = new CShopProductList;
}

CShopList::~CShopList() // OK
{
    SAFE_DELETE(m_CategoryListPtr);
    SAFE_DELETE(m_PackageListPtr);
    SAFE_DELETE(m_ProductListPtr);
}

WZResult CShopList::LoadCategroy(const wchar_t* szFilePath) // OK
{
    WZResult result;
    const std::optional<std::string> bytes = GameShop::ScriptText::Read(szFilePath);
    if (!bytes)
    {
        result.SetResult(PT_LOADLIBRARY, 0, L"category file open fail");
        return result;
    }

    this->GetCategoryListPtr()->Clear();

    const std::vector<std::wstring> lines = GameShop::ScriptText::Lines(*bytes);
    int rowsParsed = 0;
    for (const std::wstring& line : lines)
    {
        CShopCategory cat;
        if (cat.SetCategory(line))
        {
            this->GetCategoryListPtr()->Append(cat);
            ++rowsParsed;
        }
    }

    // Make a zero-row decode impossible to mistake for success: rowsParsed=0 with lines read
    // shows in muConsoleDebug instead of a silently empty shop grid.
    g_ConsoleDebug->Write(MCD_NORMAL, L"[XShop] LoadCategroy: parsed %d category rows from %d lines <%ls>", rowsParsed,
                          static_cast<int>(lines.size()), szFilePath);
    return result;
}

WZResult CShopList::LoadPackage(const wchar_t* szFilePath) // OK
{
    WZResult result;
    const std::optional<std::string> bytes = GameShop::ScriptText::Read(szFilePath);
    if (!bytes)
    {
        result.SetResult(4, 0, L"package file open fail");
        return result;
    }

    this->GetPackageListPtr()->Clear();

    for (const std::wstring& line : GameShop::ScriptText::Lines(*bytes))
    {
        CShopPackage pack;
        if (pack.SetPackage(line))
        {
            this->GetPackageListPtr()->Append(pack);
            this->GetCategoryListPtr()->InsertPackage(pack.ProductDisplaySeq, pack.PackageProductSeq);
        }
    }
    return result;
}

WZResult CShopList::LoadProduct(const wchar_t* szFilePath) // OK
{
    WZResult result;
    const std::optional<std::string> bytes = GameShop::ScriptText::Read(szFilePath);
    if (!bytes)
    {
        result.SetResult(4, 0, L"product file open fail");
        return result;
    }

    this->GetProductListPtr()->Clear();

    for (const std::wstring& line : GameShop::ScriptText::Lines(*bytes))
    {
        CShopProduct product;
        if (product.SetProduct(line))
        {
            this->GetProductListPtr()->Append(product);
        }
    }
    return result;
}

void CShopList::SetCategoryListPtr(CShopCategoryList* CategoryListPtr) // OK
{
    m_CategoryListPtr = CategoryListPtr;
}

void CShopList::SetPackageListPtr(CShopPackageList* PackagePtr) // OK
{
    m_PackageListPtr = PackagePtr;
}

void CShopList::SetProductListPtr(CShopProductList* ProductListPtr) // OK
{
    m_ProductListPtr = ProductListPtr;
}

#endif
