/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "ets_selection_engine_setting.h"
#include "selection_system_ability_utils.h"
#include "selection_listener_impl.h"
#include <vector>

namespace OHOS {
namespace SelectionFwk {

std::shared_ptr<EtsSelectionEngineSetting> EtsSelectionEngineSetting::selectionDelegate_ = nullptr;
std::mutex EtsSelectionEngineSetting::selectionMutex_;
std::recursive_mutex EtsSelectionEngineSetting::listenerMutex_;
sptr<ISelectionListener> EtsSelectionEngineSetting::listenerStub_ = nullptr;
sptr<IRemoteObject::DeathRecipient> EtsSelectionEngineSetting::saDeathRecipient_ = nullptr;
bool EtsSelectionEngineSetting::saRecipientAttached_ = false;

static constexpr size_t MAX_CALLBACKS_PER_TYPE = 50;

namespace {
class SelectionSADeathRecipient : public IRemoteObject::DeathRecipient {
public:
    void OnRemoteDied(const wptr<IRemoteObject> &object) override
    {
        SELECTION_HILOGE("selection SA died, clear stale listener stub");
        EtsSelectionEngineSetting::OnSADied();
    }
};
} // namespace

static void convertSelectionInfo (const SelectionInfo &selectionInfo, ohos::selectionInput::selectionManager::SelectionInfo& info)
{
    info.startDisplayX = selectionInfo.startDisplayX;
    info.startDisplayY = selectionInfo.startDisplayY;
    info.endDisplayX = selectionInfo.endDisplayX;
    info.endDisplayY = selectionInfo.endDisplayY;
    info.startWindowX = selectionInfo.startWindowX;
    info.startWindowY = selectionInfo.startWindowY;
    info.endWindowX = selectionInfo.endWindowX;
    info.endWindowY = selectionInfo.endWindowY;
    info.displayID = selectionInfo.displayId;
    info.windowID = selectionInfo.windowId;
    info.bundleName = selectionInfo.bundleName;
}
int32_t EtsSelectionEngineSetting::OnSelectionEvent(const SelectionInfo &selectionInfo)
{
    //selectionComplete
    const std::string type = callbackType_SelectionComplete;
    std::vector<callbackTypePara> callbackVec;
    {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        callbackVec = EtsCbMap_[type];
    }
    if (callbackVec.empty()) {
        SELECTION_HILOGE("callback of selecationComplete is empty");
        return -1;
    }
    ohos::selectionInput::selectionManager::SelectionInfo info{
        ohos::selectionInput::selectionManager::SelectionType::from_value(static_cast<int32_t>(selectionInfo.selectionType)),
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, std::string()};
    convertSelectionInfo(selectionInfo, info);
    for (auto &func : callbackVec) {
        func(info);
    }
    return 0;
}

int32_t EtsSelectionEngineSetting::Subscribe(const std::string &type, callbackTypePara &&cb)
{
    SELECTION_HILOGI("EtsSelectionEngineSetting::Subscribe type: %{public}s.", type.c_str());
    SFErrorCode regErr = EXCEPTION_SUCCESS;
    auto engine = EtsSelectionEngineSetting::GetEtsSelectionEngineSetting(&regErr);
    if (engine == nullptr) {
        SELECTION_HILOGE("engine is nullptr.");
        return EXCEPTION_SELECTION_SERVICE;
    }

    if (regErr != EXCEPTION_SUCCESS) {
        SELECTION_HILOGE("register listener to service failed, errCode: %{public}d!", regErr);
        return regErr;
    }
    return engine->RegisterListener(type, std::forward<callbackTypePara>(cb));
}
void EtsSelectionEngineSetting::UnSubscribe(const std::string &type, const callbackTypePara &cb)
{
    SELECTION_HILOGI("EtsSelectionEngineSetting::Subscribe type: %{public}s.", type.c_str());
    auto engine = EtsSelectionEngineSetting::GetEtsSelectionEngineSetting();
    if (engine == nullptr) {
        SELECTION_HILOGE("engine is nullptr.");
        return;
    }

    engine->UnRegisterListener(type, cb);
}

void EtsSelectionEngineSetting::UnSubscribe(const std::string &type)
{
    SELECTION_HILOGI("EtsSelectionEngineSetting::Subscribe type: %{public}s.", type.c_str());
    auto engine = EtsSelectionEngineSetting::GetEtsSelectionEngineSetting();
    if (engine == nullptr) {
        SELECTION_HILOGE("engine is nullptr.");
        return;
    }

    engine->UnRegisterListener(type);
}

SFErrorCode EtsSelectionEngineSetting::Register()
{
    auto delegate = GetEtsSelectionEngineSetting();
    if (delegate == nullptr) {
        SELECTION_HILOGE("failed to get delegate!");
        return EXCEPTION_SELECTION_SERVICE;
    }
    
    return RegisterListenerToService(delegate);
}

std::shared_ptr<EtsSelectionEngineSetting> EtsSelectionEngineSetting::GetEtsSelectionEngineSetting(
    SFErrorCode *errCode)
{
    if (errCode != nullptr) {
        *errCode = EXCEPTION_SUCCESS;
    }
    if (selectionDelegate_ == nullptr) {
        std::lock_guard<std::mutex> lock(selectionMutex_);
        if (selectionDelegate_ == nullptr) {
            std::shared_ptr<EtsSelectionEngineSetting> delegate(new EtsSelectionEngineSetting());
            if (delegate == nullptr) {
                SELECTION_HILOGE("EtsSelectionEngineSetting is nullptr!");
                return nullptr;
            }
            selectionDelegate_ = delegate;
        }
    }
    bool needRegister = false;
    {
        std::lock_guard<std::recursive_mutex> lock(listenerMutex_);
        needRegister = (listenerStub_ == nullptr && selectionDelegate_ != nullptr);
        if (needRegister) {
            SELECTION_HILOGI("listenerStub_ is null, attempting to re-register listener.");
        }
    }
    if (needRegister) {
        SFErrorCode regErr = RegisterListenerToService(selectionDelegate_);
        if (errCode != nullptr) {
            *errCode = regErr;
        }
    }
    return selectionDelegate_;
}

void EtsSelectionEngineSetting::OnSADied()
{
    std::lock_guard<std::recursive_mutex> lock(listenerMutex_);
    listenerStub_ = nullptr;
    saRecipientAttached_ = false;
}

SFErrorCode EtsSelectionEngineSetting::RegisterListenerToService(std::shared_ptr<EtsSelectionEngineSetting> &selectionEnging)
{
    auto proxy = SelectionSystemAbilityUtils::GetSelectionSystemAbility();
    if (proxy == nullptr) {
        SELECTION_HILOGE("selection system ability is nullptr!");
        return EXCEPTION_SELECTION_SERVICE;
    }
    sptr<ISelectionListener> listenerStub;
    {
        std::lock_guard<std::recursive_mutex> lock(listenerMutex_);
        if (listenerStub_ != nullptr) {
            return EXCEPTION_SUCCESS;
        }
        listenerStub_ = new (std::nothrow) SelectionListenerImpl(selectionEnging);
        if (listenerStub_ == nullptr) {
            SELECTION_HILOGE("Failed to create SelectionListenerImpl instance.");
            return EXCEPTION_SELECTION_SERVICE;
        }
        listenerStub = listenerStub_;
    }
    {
        std::lock_guard<std::recursive_mutex> lock(listenerMutex_);
        if (saDeathRecipient_ == nullptr) {
            saDeathRecipient_ = new (std::nothrow) SelectionSADeathRecipient();
        }
        if (saDeathRecipient_ != nullptr && !saRecipientAttached_ &&
            proxy->AsObject()->AddDeathRecipient(saDeathRecipient_)) {
            saRecipientAttached_ = true;
        }
    }
    SELECTION_HILOGI("Begin calling SA RegisterListener!");
    if (proxy->RegisterListener(listenerStub) != ERR_OK) {
        std::lock_guard<std::recursive_mutex> lock(listenerMutex_);
        if (listenerStub_ == listenerStub) {
            listenerStub_ = nullptr;
        }
        return EXCEPTION_SELECTION_SERVICE;
    }

    return EXCEPTION_SUCCESS;
}

SFErrorCode EtsSelectionEngineSetting::RegisterListener(const std::string &type, callbackTypePara &&cb)
{
    SELECTION_HILOGI("RegisterListener %{public}s", type.c_str());
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    auto typeIt = EtsCbMap_.find(type);
    if (typeIt == EtsCbMap_.end() || typeIt->second.empty()) {
        SELECTION_HILOGI("methodName %{public}s is not registered!", type.c_str());
    }
    static const std::vector<callbackTypePara> emptyCallbacks;
    const auto &callbacks = (typeIt != EtsCbMap_.end()) ? typeIt->second : emptyCallbacks;
    bool ret = std::any_of(callbacks.begin(), callbacks.end(), [&cb](const auto &callback) {
        return callback == cb;
    });
    if (ret) {
        SELECTION_HILOGI("EtsSelectionEngineSetting callback already registered!");
        return EXCEPTION_SUCCESS;
    }
    if (callbacks.size() >= MAX_CALLBACKS_PER_TYPE) {
        SELECTION_HILOGE("too many callbacks for %{public}s, size: %{public}zu, reject",
            type.c_str(), callbacks.size());
        return EXCEPTION_TOO_FREQUENT;
    }

    SELECTION_HILOGI("add %{public}s callbackObj into EtsCbMap_.", type.c_str());
    EtsCbMap_[type].push_back(std::move(cb));
    return EXCEPTION_SUCCESS;
}
void EtsSelectionEngineSetting::UnRegisterListener(const std::string &type, const callbackTypePara &cb)
{
    SELECTION_HILOGI("unregister listener: %{public}s.", type.c_str());
    bool allEmpty = false;
    {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        if (EtsCbMap_.empty() || EtsCbMap_.find(type) == EtsCbMap_.end()) {
            SELECTION_HILOGE("methodName %{public}s is not unregistered!", type.c_str());
            return;
        }

        for (auto item = EtsCbMap_[type].begin(); item != EtsCbMap_[type].end(); item++) {
            if ((cb == *item)) {
                EtsCbMap_[type].erase(item);
                break;
            }
        }
        if (EtsCbMap_[type].empty()) {
            EtsCbMap_.erase(type);
        }
        allEmpty = EtsCbMap_.empty();
    }

    if (allEmpty) {
        auto proxy = SelectionSystemAbilityUtils::GetSelectionSystemAbility();
        sptr<ISelectionListener> stubToUnregister;
        {
            std::lock_guard<std::recursive_mutex> lock(listenerMutex_);
            if (proxy == nullptr || listenerStub_ == nullptr) {
                SELECTION_HILOGE("selection system ability or listenerStub_ is nullptr!");
                return;
            }
            stubToUnregister = listenerStub_;
            listenerStub_ = nullptr;
        }
        proxy->UnregisterListener(stubToUnregister);
    }
}

void EtsSelectionEngineSetting::UnRegisterListener(const std::string &type)
{
    SELECTION_HILOGI("unregister listener: %{public}s.", type.c_str());
    bool allEmpty = false;
    {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        if (EtsCbMap_.empty() || EtsCbMap_.find(type) == EtsCbMap_.end()) {
            SELECTION_HILOGE("methodName %{public}s is not unregistered!", type.c_str());
            return;
        }

        EtsCbMap_.erase(type);
        allEmpty = EtsCbMap_.empty();
    }

    if (allEmpty) {
        auto proxy = SelectionSystemAbilityUtils::GetSelectionSystemAbility();
        sptr<ISelectionListener> stubToUnregister;
        {
            std::lock_guard<std::recursive_mutex> lock(listenerMutex_);
            if (proxy == nullptr || listenerStub_ == nullptr) {
                SELECTION_HILOGE("selection system ability or listenerStub_ is nullptr!");
                return;
            }
            stubToUnregister = listenerStub_;
            listenerStub_ = nullptr;
        }
        proxy->UnregisterListener(stubToUnregister);
    }
}

} // namespace SelectionFwk
} // namespace OHOS
