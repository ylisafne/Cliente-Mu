//************************************************************************
//
// Decompiled by @myheart, @synth3r
// <https://forum.ragezone.com/members/2000236254.html>
//
//
// FILE: BannerInfoList.cpp
//
//

#include "stdafx.h"
#ifdef KJH_ADD_INGAMESHOP_UI_SYSTEM
#include "BannerInfoList.h"
#include "BannerInfo.h"
#include "ShopScriptText.h"

#include <optional>
#include <string>

CBannerInfoList::CBannerInfoList() // OK
{
    this->Clear();
}

CBannerInfoList::~CBannerInfoList() // OK
{
}

WZResult CBannerInfoList::LoadBanner(std::wstring strDirPath, std::wstring strScriptFileName, bool bDonwLoad)
{
    WZResult result;
    const std::optional<std::string> bytes = GameShop::ScriptText::Read(strDirPath + strScriptFileName);
    if (!bytes)
    {
        result.SetResult(6, 0, L"Banner file open fail");
        return result;
    }

    this->Clear();

    for (const std::wstring& line : GameShop::ScriptText::Lines(*bytes))
    {
        CBannerInfo info;
        if (info.SetBanner(line, strDirPath, bDonwLoad))
        {
            this->Append(info);
        }
    }
    return result;
}

void CBannerInfoList::Clear() // OK
{
    this->m_BannerInfos.clear();
}

int CBannerInfoList::GetSize() // OK
{
    return this->m_BannerInfos.size();
}

void CBannerInfoList::Append(CBannerInfo banner) // OK
{
    this->m_BannerInfos.insert(std::make_pair(banner.BannerSeq, banner));
}

void CBannerInfoList::SetFirst() // OK
{
    this->m_BannerInfoIter = this->m_BannerInfos.begin();
}
bool CBannerInfoList::GetNext(CBannerInfo& banner) // OK
{
    if (this->m_BannerInfoIter == this->m_BannerInfos.end())
        return 0;

    banner = this->m_BannerInfoIter->second;

    this->m_BannerInfoIter++;
    return 1;
}
#endif
