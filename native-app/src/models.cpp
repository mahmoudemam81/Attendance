#include "models.h"

const wchar_t* kAttPresent = L"حاضر";
const wchar_t* kAttAbsent = L"غائب";
const wchar_t* kAttLeave = L"إجازة";
const wchar_t* kAttMission = L"مأمورية";
const wchar_t* kAttPermission = L"إذن";
const wchar_t* kAttWeeklyRest = L"راحة أسبوعية";
const wchar_t* kAttHoliday = L"عطلة رسمية";

const wchar_t* kLeaveAnnual = L"اعتيادية";
const wchar_t* kLeaveCasual = L"عارضة";
const wchar_t* kLeaveSick = L"مرضية";

const wchar_t* kSvcActive = L"على رأس العمل";
const wchar_t* kSvcDelegated = L"منتدب";
const wchar_t* kSvcLongLeave = L"إجازة طويلة";
const wchar_t* kSvcLeft = L"ترك الخدمة";

vector<wstring> AllAttendanceStatuses() {
    vector<wstring> v;
    v.push_back(kAttPresent);
    v.push_back(kAttAbsent);
    v.push_back(kAttLeave);
    v.push_back(kAttMission);
    v.push_back(kAttPermission);
    v.push_back(kAttWeeklyRest);
    v.push_back(kAttHoliday);
    return v;
}

vector<wstring> AllLeaveTypes() {
    vector<wstring> v;
    v.push_back(kLeaveAnnual);
    v.push_back(kLeaveCasual);
    v.push_back(kLeaveSick);
    return v;
}

vector<wstring> AllServiceStatuses() {
    vector<wstring> v;
    v.push_back(kSvcActive);
    v.push_back(kSvcDelegated);
    v.push_back(kSvcLongLeave);
    v.push_back(kSvcLeft);
    return v;
}
