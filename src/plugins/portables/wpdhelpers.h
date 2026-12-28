// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin for Open Salamander
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	wpdhelpers.h
	Helper functions.
*/

#pragma once

#include "fx.h"

/// Names and texts of a device are Unicode; the narrow CFxString carries them as
/// UTF-8 (WTF-8, nothing lost), the way they reach Salamander.
static inline CFxString WpdTextU8(const std::wstring& text)
{
    CFxString s;
    char* u8 = SplWToU8Alloc(text.c_str());
    if (u8 != nullptr)
    {
        s = u8;
        free(u8);
    }
    return s;
}

static inline HRESULT WINAPI WpdGetDateTimeValue(
    _In_ IPortableDeviceValues* values,
    _In_ REFPROPERTYKEY key,
    _Out_ SYSTEMTIME& time)
{
    HRESULT hr;
    PROPVARIANT v;

    hr = values->GetValue(key, &v);
    if (SUCCEEDED(hr))
    {
        if (v.vt == VT_DATE)
        {
            if (!::VariantTimeToSystemTime(v.date, &time))
            {
                hr = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
            }
        }
        else if (v.vt == VT_ERROR && FAILED(v.scode))
        {
            hr = v.scode;
        }
        else
        {
            _ASSERTE(0);
            hr = E_FAIL;
        }

        ::PropVariantClear(&v);
    }

    return hr;
}

static inline HRESULT WINAPI WpdGetDateTimeValue(
    _In_ IPortableDeviceValues* values,
    _In_ REFPROPERTYKEY key,
    _Out_ FILETIME& time)
{
    HRESULT hr;
    SYSTEMTIME st;

    hr = WpdGetDateTimeValue(values, key, st);
    if (SUCCEEDED(hr))
    {
        FILETIME local;

        if (!::SystemTimeToFileTime(&st, &local) || !::LocalFileTimeToFileTime(&local, &time))
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
        }
    }

    return hr;
}
