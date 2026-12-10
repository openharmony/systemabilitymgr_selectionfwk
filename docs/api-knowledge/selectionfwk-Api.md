# selectionfwk API实体知识

按API组组织，每组一张五维表：**接口定义、语义与场景、规格与约束、知识关联、代码与符号**。路径相对仓根；机制细节（按需生命周期、划词状态机、取词链路、面板管理、配置双轨）见 [../knowledge/selectionfwk-Technology.md](../knowledge/selectionfwk-Technology.md) 与 [../knowledge/glossary.md](../knowledge/glossary.md)，本页聚焦"对外契约"。

> 源码基线：`36b5f97d72280d1dd964f7e3af4310f40290d1cc`（基线日期：2026-11-25）。
> API分组与总览见 [api-inventory.md](api-inventory.md)；只摘录本模块**对外承诺**的方法，内部辅助函数不入本页。

## 划词内容查询客户端（SelectionClient）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_kits/selection_client/include/selection_client.h`（libselection_client.z.so；`interfaces/inner_kits/selection_client/BUILD.gn`：version_script 以 `selection_client.versionscript` 为界（仅导出 *SelectionClient*），innerapi_tags 含 platformsdk；bundle.json build.inner_kits 唯一条目） |
| 关键方法 | `SelectionClient::GetInstance()` 进程内单例（SELECTION_API 默认可见性宏，见 `interfaces/inner_kits/selection_client/include/visibility.h`）；`int32_t GetSelectionContent(std::string& selectionContent)` 同步查询当前划词文本 |
| 数据类型 | 出参为 std::string（划词文本）；错误码取 ErrorCode 枚举（见"规格与约束"） |
| 获取方式 | GetInstance 直接引用，无需初始化与销毁 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 同步调用：经 samgr 取 SA 8500 代理后转发 GetSelectionContent 请求，返回值即**最终结果**（取词受服务端时序约束，见 [../knowledge/glossary.md](../knowledge/glossary.md) 取词时序 flag 一节：仅划词事件链路完成后可取） |
| 典型调用流程 | GetInstance→GetSelectionContent(content)→按返回码分支（0成功，content为划词文本） |
| 前置条件 | SA 8500 可达（未拉起时按需启动）；调用方进程具备系统侧调用身份（platformsdk面） |
| 后置状态 | 纯查询，无副作用 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | inner-api 面（platformsdk），面向系统内部消费方；取词结果含用户文本，调用方自行负责不落敏感日志 |
| 错误码 | `utils/include/selection_log.h` ErrorCode 枚举：NO_ERROR 0；ERROR_PARAMETER_CHECK_FAILED、ERROR_SELECTION_SERVICE（SA管理器或代理不可达）、ERROR_PANEL_DESTROYED、ERROR_INVALID_OPERATION 依次追加（枚举无显式赋值，禁止重排） |
| 线程与并发 | 单例无状态，每次调用独立取代理；可多线程调用 |
| 容量与配额 | 划词文本长度受剪贴板链路上限约束（MAX_PASTERBOARD_TEXT_LENGTH 2000，UTF-8中文按3字节计，见 `service/include/selection_input_monitor.h` 常量） |
| 稳定性等级 | 符号清单冻结：导出面仅 SelectionClient 符号，签名变更需 platformsdk 兼容评审 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | samgr（GetSystemAbility 8500）；IDL 生成代理 iselection_service |
| 下游影响 | 触发 SA 8500 按需拉起（若未运行）；取词链路经服务端插件（粘贴板/数据库，见 [../knowledge/selectionfwk-Technology.md](../knowledge/selectionfwk-Technology.md) 划词取词链路一节） |
| 平级关联 | 应用侧取词走 selectionManager JS模块的 getSelectionContent；本组为系统侧C++同能力 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_kits/selection_client/include/selection_client.h` |
| 实现入口 | `frameworks/native/selection_client/selection_client.cpp`（源码与 inner_kits 目标共同编译） |
| IPC接口码/协议 | 经 `interfaces/idl/ISelectionService.idl` 生成代理（接口码由 idl_tool 生成于构建目录） |
| 测试参考 | `test/unittest`（selection_service_test.cpp 等覆盖客户端链路，mock 位于 `test/unittest/mock`） |

## SA 8500 IPC契约（ISelectionService / ISelectionListener）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/idl/ISelectionService.idl`、`interfaces/idl/ISelectionListener.idl`（idl_tool 生成 selection_service_proxy/stub、selection_listener_proxy/stub 源集，`interfaces/idl/BUILD.gn`；生成物落构建目录，勿手改） |
| 关键方法 | ISelectionService：`RegisterListener([in] ISelectionListener listener)` 订阅划词事件、`UnregisterListener([in] ISelectionListener listener)` 退订、`GetSelectionContent([out] String selectionContent)` 取词；ISelectionListener 回调：`OnSelectionChange([in] SelectionInfoData selectionInfoData)` 划词发生、`FocusChange([in] SelectionFocusChangeInfo focusChangeInfo)` 焦点变化 |
| 数据类型 | sequenceable `common/selection_data_inner.h`：SelectionInfoData（字段序：selectionType int8、startDisplayX/Y、endDisplayX/Y、startWindowX/Y、endWindowX/Y 共8个int32坐标、displayId/windowId uint32、bundleName string）；SelectionFocusChangeInfo（windowId int32、displayId uint64、pid/uid int32、windowType uint32、isFocused bool、source uint32：WindowManager/InputManager）；枚举 `common/selection_interface.h`：SelectionType（MOVE_SELECTION 1、DOUBLE_CLICKED_SELECTION 2、TRIPLE_CLICKED_SELECTION 3）；SelectionInfo 结构与 SelectionInterface.OnSelectionEvent（进程内监听抽象） |
| 获取方式 | 客户端经 samgr GetSystemAbility(8500) 后 iface_cast；扩展应用侧由框架代持订阅 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | RegisterListener 为**受理+校验**语义：服务端先经 SelectionAppValidator 校验调用方（uid与配置的扩展应用白名单匹配），通过后订阅生效；OnSelectionChange 回调在**服务端事件线程**派发，回调内禁止阻塞 |
| 典型调用流程 | 扩展应用侧由 selectionManager 框架封装：划词识别（输入状态机）→ OnSelectionChange(SelectionInfoData) → 扩展应用回调取词/弹面板 → FocusChange 驱动面板显隐联动 |
| 前置条件 | SA 8500 已按需拉起（`sa_profile/8500.json`：sys.selection.switch=on 或 usual.event.USER_SWITCHED 触发）；订阅方通过应用校验 |
| 后置状态 | 订阅关系常驻直至退订或订阅方死亡（死亡通知清理）；UnregisterListener 后不再回调 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 服务端校验调用方 uid（sys.selection.uid）与扩展应用（sys.selection.app，默认 com.selection.selectionapplication/SelectionExtensionAbility）；服务进程 apl system_basic、SELinux 域 u:r:selection_service:s0（`etc/init/selection_service.cfg`） |
| 错误码 | 服务端统一 ErrorCode 枚举（`utils/include/selection_log.h`）；参数非法返回 ERROR_PARAMETER_CHECK_FAILED |
| 线程与并发 | 回调在服务端 IPC 线程；SelectionInfoData/FocusChangeInfo 均为值拷贝 parcel，回调处理需自带线程边界 |
| 容量与配额 | 双击识别 550ms、三击 300ms、位移偏移上限 10px（`service/include/selection_input_monitor.h` 常量，划词判定阈值） |
| 稳定性等级 | IPC契约冻结：IDL 方法只追加、parcel 字段序禁重排（旧版本兼容）；SA ID 8500 跨仓登记于 samgr `system_ability_definition.h` |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | samgr（SA注册与按需启停，见 [../knowledge/selectionfwk-Technology.md](../knowledge/selectionfwk-Technology.md) SA 8500 按需生命周期一节）；输入事件（MMI经状态机识别，见 划词识别状态机一节） |
| 下游影响 | 扩展应用进程拉起（SelectionExtensionAbilityConnection，AAFwk 连接）；取词经插件链（粘贴板一次性订阅、Ctrl+C 注入） |
| 平级关联 | samgr/safwk 三仓咬合体系：SA注册查询依赖 samgr，本仓作为 SA 使用方接入（ID登记跨仓同步） |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/idl/ISelectionService.idl` |
| 实现入口 | 服务端 `service/src/selection_service.cpp`（SelectionService : SystemAbility(8500) + SelectionServiceStub）；应用校验 `service/src/selection_app_validator.cpp` |
| IPC接口码/协议 | idl_tool 生成分发（`interfaces/idl/BUILD.gn` 的 idl_gen_interface）；parcel 序列化 `common/selection_data_inner.h` |
| 测试参考 | `test/fuzztest/selectioninputability_fuzzer`、`test/fuzztest/selectioninputlistener_fuzzer`；单测 `test/unittest/selection_service_test.cpp` |

## 面板管理原生接口（SelectionAbility / SelectionPanel）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `frameworks/native/selection_ability/include/selection_ability.h`、`selection_panel.h`、`panel_info.h`、`panel_status_listener.h`（selection_ability，`frameworks/native/selection_ability/BUILD.gn`） |
| 关键方法 | SelectionAbility 单例：`CreatePanel(context, panelInfo, selectionPanel)` 创建面板实例、`DestroyPanel`、`ShowPanel`、`HidePanel`、`Dispose(winId)` 按窗口释放；SelectionPanel：`CreatePanel(context, panelInfo)`、`DestroyPanel`、`SetUiContent(contentInfo, napi_env或ani_env)`、`ShowPanel`、`HidePanel`、`StartMoving`、`MoveTo(x, y)`、`GetPanelType`、`SetPanelStatusListener(listener, type)`、`ClearPanelListener(type)`、`GetWindowId`、`IsPanelShowing` |
| 数据类型 | `frameworks/native/selection_ability/include/panel_info.h`：PanelType（MENU_PANEL 1、MAIN_PANEL 2）、PanelInfo{panelType, x, y, width, height}、ImmersiveMode 枚举；SelectionWindowStatus（HIDDEN/DESTROYED/NONE，`selection_panel.h`）；INVALID_WINDOW_ID 0 |
| 获取方式 | SelectionAbility::GetInstance()（sptr单例）；面板实例经 CreatePanel 获取并由调用方持有 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 进程内管理划词浮窗（非IPC）：CreatePanel 建窗（Rosen Window），Show/Hide 控制显隐，StartMoving/MoveTo 位置控制；面板生命周期与窗口绑定，Destroy 后再操作返回 ERROR_PANEL_DESTROYED |
| 典型调用流程 | 划词回调中 CreatePanel→SetUiContent→ShowPanel→（状态监听）→HidePanel→DestroyPanel |
| 前置条件 | 进程为已配置的划词扩展应用；SA 8500 存在（IsSelectionSystemAbilityExistent 校验）；同类型面板唯一（HasPanelOfType） |
| 后置状态 | 面板窗口销毁后 winId 失效；Dispose(winId) 供窗口侧联动清理 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 面板窗口创建走扩展应用身份（apl system_basic 起的服务配置）；浮窗权限按窗口管理侧规则 |
| 错误码 | ErrorCode 枚举：ERROR_PANEL_DESTROYED（面板已销毁）、ERROR_INVALID_OPERATION（重复建、类型冲突等） |
| 线程与并发 | listenerMutex_（shared_mutex）保护监听器；面板操作建议单线程串行（浮窗生命周期串行化，见 [../knowledge/selectionfwk-Technology.md](../knowledge/selectionfwk-Technology.md) 面板管理机制一节） |
| 容量与配额 | MENU_PANEL 与 MAIN_PANEL 各类型单实例；SetUiContent 有等待标志（isWaitSetUiContent_） |
| 稳定性等级 | 原生底座面：随 NAPI/Taihe 应用面演进，结构性变更需同步三处语言面 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | Rosen 窗口管理（Window/WindowOption）；AbilityRuntime Context |
| 下游影响 | 扩展应用浮窗呈现；面板状态回调（PanelStatusListener：hidden/destroyed） |
| 平级关联 | selectionPanel JS模块与本组一一映射（JS 侧薄封装）；SelectionAbility 提供进程内多面板管理视角 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `frameworks/native/selection_ability/include/selection_ability.h` |
| 实现入口 | `frameworks/native/selection_ability/src/selection_ability.cpp`、`selection_panel.cpp`、`selection_listener_impl.cpp` |
| IPC接口码/协议 | 无（进程内），窗口操作走窗口管理接口 |
| 测试参考 | `test/unittest/selection_panel_test.cpp` |

## 划词扩展应用接入面（SelectionExtension / ETS声明）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | 原生底座：`frameworks/native/selection_extension/include/selection_extension.h`（SelectionExtension : ExtensionBase<SelectionExtensionContext>）及 selection_extension_context.h、selection_extension_module_loader.h、js_selection_extension.h、ets_selection_extension.h 等（selection_extension_ability_native 等目标）；ETS声明：`frameworks/ets/ets/@ohos.selectionInput.SelectionExtensionAbility.ets`、`frameworks/ets/ets/@ohos.selectionInput.SelectionExtensionContext.ets` |
| 关键方法 | 应用侧声明 SelectionExtensionAbility 扩展（模块加载器 SelectionExtensionModuleLoader）；生命周期 Init/OnForeground/OnBackground 等经扩展框架；上下文 SelectionExtensionContext 提供扩展内能力访问 |
| 数据类型 | 扩展类型 31（划词扩展，见 [../knowledge/glossary.md](../knowledge/glossary.md) 划词扩展应用一节）；AbilityRuntimeInfo{userId, bundleName, abilityName}（`service/include/selection_common.h`，服务端连接对端信息） |
| 获取方式 | 应用在 module.json5 声明扩展类型后由系统按需连接拉起；服务端连接器 SelectionExtensionAbilityConnection（`service/include/selection_service.h`） |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 划词事件的目标呈现方接入面：SA 8500 校验通过后经 AAFwk 连接扩展应用进程，OnSelectionChange 到达时扩展应用弹面板呈现候选操作 |
| 典型调用流程 | 产品配置 sys.selection.app 指定扩展→划词发生→服务端 SelectionAppValidator 校验→SelectionExtensionAbilityConnection 连接→扩展进程回调链（JS 侧 on）→面板呈现 |
| 前置条件 | 应用已声明该扩展类型并通过安装校验；uid 与配置匹配 |
| 后置状态 | 扩展进程由系统管理生命周期（按需拉起与回收） |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 服务端 SelectionAppValidator 校验 uid/bundle（白名单=sys.selection.app 与 sys.selection.uid）；应用侧访问按扩展框架权限体系 |
| 错误码 | 连接失败走服务端 ErrorCode 链路（ERROR_SELECTION_SERVICE/ERROR_INVALID_OPERATION） |
| 线程与并发 | 扩展生命周期回调在应用主线程（扩展框架约定） |
| 容量与配额 | 同一时刻仅一个已配置扩展生效（配置单值） |
| 稳定性等级 | ETS 声明文件在仓内随代码同版本演进（sdk声明：`interface/sdk-js/zh-cn/api/@ohos.selectionInput.SelectionExtensionAbility.d.ts` 等，工作区路径）；系统 API（d.ts @systemapi [since 20-23]，扩展应用须为系统应用）；扩展类型编号（31）为跨仓契约 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | AAFwk 扩展框架（ExtensionBase，跨仓）；安装与签名校验（跨仓包管理） |
| 下游影响 | 扩展进程内获得 selectionManager/selectionPanel 能力 |
| 平级关联 | selectionManager JS模块的 on/off 即本面的进程内回调呈现 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `frameworks/native/selection_extension/include/selection_extension.h`、`frameworks/ets/ets/@ohos.selectionInput.SelectionExtensionAbility.ets` |
| 实现入口 | `frameworks/native/selection_extension/src/selection_extension.cpp`、`js_selection_extension.cpp`；NAPI 侧 `frameworks/js/napi/selection_extension_ability` |
| IPC接口码/协议 | 连接经 AAFwk AbilityConnectionStub（`service/include/selection_service.h` 内 SelectionExtensionAbilityConnection） |
| 测试参考 | `test/unittest/ability_manager_plugin_impl_test.cpp`（连接链路插件侧） |

## selectionManager JS模块（selectionInput.selectionManager）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 模块与产物 | napi 模块名 selectionInput.selectionManager（`frameworks/js/napi/selection_ability/selection_engine_module.cpp` 注册；目标 selectionmanager_napi；导出约束 `frameworks/js/napi/selection_framework.map`） |
| 关键方法 | 模块级函数（`frameworks/js/napi/selection_ability/js_selection_engine_setting.cpp` Init 注册）：`on(event, callback)` / `off(event, callback)` 订阅退订、`getSelectionContent` 取词、`createPanel(context, panelInfo)` / `destroyPanel(panel)` 面板创建销毁（Promise 返回，面板实例为返回值）；模块导出 SelectionType 属性。合法事件名经 `common/event_checker.cpp` 校验：划词事件仅 "selectionCompleted"，面板实例事件 "destroyed"/"hidden"。面板实例方法（`frameworks/js/napi/selection_ability/js_panel.cpp` 注册的面板类）：`setUiContent` / `show` / `hide` / `startMoving` / `moveTo` / `moveToGlobalDisplay` / `on` / `off` |
| 数据类型 | 划词事件字段绑定（endDisplayX/endDisplayY/endWindowX/endWindowY/displayID/bundleName 等，见 `frameworks/js/napi/selection_ability/js_selection_engine_setting.cpp`）；BusinessError.code/message 沿用 ErrorCode 枚举值 |
| 获取方式 | import @ohos.selectionInput.selectionManager（sdk声明文件：`interface/sdk-js/zh-cn/api/@ohos.selectionInput.selectionManager.d.ts`，工作区路径，标注 @systemapi [since 20-23]、@since 20 dynamic / 24 static；ETS 声明在仓内 `frameworks/ets/ets`） |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 划词扩展应用的进程内主入口：on/off 对应 SA 订阅的本地呈现（合法事件名经 `common/event_checker.cpp` 白名单校验）；getSelectionContent 转发取词请求；createPanel/destroyPanel 为面板创建销毁入口（返回 Promise，面板实例承载其余操作） |
| 典型调用流程 | import→on('selectionCompleted', cb)→回调中取词/经 createPanel(context, panelInfo) 创建面板并实例操作→destroyPanel→off 退订 |
| 前置条件 | 调用方为已配置的划词扩展应用；SA 8500 运行中 |
| 后置状态 | off 后无回调；面板若未销毁需显式 destroyPanel |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 仅划词扩展应用可用（服务端校验 uid 白名单） |
| 错误码 | BusinessError 映射 ErrorCode（0 成功、参数错、服务不可达等） |
| 线程与并发 | 回调在 JS 线程；重订阅同事件覆盖式处理 |
| 容量与配额 | 取词频控见 [../knowledge/glossary.md](../knowledge/glossary.md) 取词频控一节（MAX_CALLS_PER_WINDOW 窗口频次上限） |
| 稳定性等级 | 应用面契约：事件名与字段名随版本评审冻结；系统 API（d.ts @systemapi [since 20-23]，仅系统应用可用，三方不可见） |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | SA 8500 订阅链（panel_listener_impl 转发）；SelectionAbility 原生底座 |
| 下游影响 | 扩展应用内业务（面板呈现、内容处理） |
| 平级关联 | selectionPanel JS模块（面板形态）与 Taihe FFI（ANI形态）为同能力多语言面 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `frameworks/js/napi/selection_ability/js_selection_engine_setting.h`（模块级方法与字段绑定声明） |
| 实现入口 | `frameworks/js/napi/selection_ability/selection_engine_module.cpp`（模块注册）、`frameworks/js/napi/selection_ability/js_panel.cpp`（面板实例方法） |
| IPC接口码/协议 | 经 IDL 生成的服务代理（进程内封装） |
| 测试参考 | `test/xts/Selection.test.ets`（XTS 标准用法范例：import 类型后 selectionManager.createPanel(context, panelInfo)） |

## selectionPanel JS模块（selectionInput.SelectionPanel）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 模块与产物 | napi 模块名 selectionInput.SelectionPanel（`frameworks/js/napi/selection_panel/selection_panel_module.cpp` 注册；目标 selectionpanel_napi） |
| 关键方法 | 本模块仅导出类型与常量：`PanelType` 属性（MENU_PANEL/MAIN_PANEL，`frameworks/js/napi/selection_panel/js_selection_panel.cpp` Init 注册，无函数导出）；应用侧经 `import { PanelInfo, PanelType } from '@ohos.selectionInput.SelectionPanel'` 导入类型后，面板创建/销毁走 selectionManager 模块的 createPanel/destroyPanel（见该组） |
| 数据类型 | PanelInfo/PanelType 字段绑定（panelType/x/y/width/height；MENU_PANEL/MAIN_PANEL） |
| 获取方式 | import @ohos.selectionInput.SelectionPanel（sdk声明文件：`interface/sdk-js/zh-cn/api/@ohos.selectionInput.SelectionPanel.d.ts`，工作区路径，同样标注 @systemapi [since 20-23]） |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 面板类型/常量的应用面导出：模块仅含 PanelType 属性（及 PanelInfo 等类型），不含面板操作函数——面板创建销毁在 selectionManager 模块，面板实例方法在该模块返回的面板实例上 |
| 典型调用流程 | 划词回调内经 selectionManager.createPanel(context, panelInfo) 建面板→实例方法设置内容/显示→状态变化后隐藏/销毁（本模块仅提供类型） |
| 前置条件 | 同 selectionManager（扩展应用身份） |
| 后置状态 | 面板窗口随销毁释放 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 同 selectionManager |
| 错误码 | 同 ErrorCode 映射（ERROR_PANEL_DESTROYED 等） |
| 线程与并发 | JS 线程串行 |
| 容量与配额 | 同类型面板单实例 |
| 稳定性等级 | 应用面契约：与原生面板接口同步演进；系统 API（d.ts @systemapi，仅系统应用可用） |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | 面板管理原生接口（G3） |
| 下游影响 | 浮窗呈现与状态监听 |
| 平级关联 | 与 selectionManager 模块配合：本模块供类型导入，操作入口在 selectionManager；Taihe 侧 `frameworks/ets/taihe/SelectionPanel/idl/ohos.selectionInput.SelectionPanel.taihe` 同样仅声明数据结构 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `frameworks/js/napi/selection_panel/js_selection_panel.cpp`（仅导出 PanelType 属性） |
| 实现入口 | `frameworks/js/napi/selection_panel/selection_panel_module.cpp`（模块注册）；面板实例方法见 `frameworks/js/napi/selection_ability/js_panel.cpp` |
| IPC接口码/协议 | 无（进程内转原生层） |
| 测试参考 | `test/unittest/selection_panel_test.cpp` |

## Taihe FFI（ohos.selectionInput）

### 接口定义

| 子维度 | 内容 |
|---|---|
| IDL与产物 | `frameworks/ets/taihe/SelectionManager/idl/ohos.selectionInput.selectionManager.taihe`、`frameworks/ets/taihe/SelectionPanel/idl/ohos.selectionInput.SelectionPanel.taihe`（构建组 selection_taihe_group，taihe_ffi_gen 生成 ANI 绑定） |
| 关键方法 | 结构镜像：PanelInfo/PanelType（MENU_PANEL 1/MAIN_PANEL 2）、SelectionType（MOUSE_MOVE 1/DOUBLE_CLICK 2/TRIPLE_CLICK 3）、SelectionInfo 字段组；模块加载经 loadLibrary("selectionManager_taihe_native.z") |
| 数据类型 | 与 ETS/NAPI 面同构（i32/u32 映射） |
| 获取方式 | ANI/Taihe 侧 import ohos.selectionInput.* |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | selectionManager/selectionPanel 的 ANI 形态：能力与 JS 面等价 |
| 典型调用流程 | Taihe 应用订阅划词→回调内面板操作（同 JS 面） |
| 前置条件 | Taihe 工具链（taihe_ffi_gen 依赖）随版本可用 |
| 后置状态 | 同 JS 面 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 同应用面（扩展应用身份） |
| 错误码 | 映射同 ErrorCode |
| 线程与并发 | ANI 线程模型 |
| 容量与配额 | 同原生面 |
| 稳定性等级 | taihe idl 与 ETS 声明同版本演进；字段名两处同步 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | taihe_ffi_gen（工具链）；原生底座 |
| 下游影响 | ANI 应用生态 |
| 平级关联 | 见 [../knowledge/glossary.md](../knowledge/glossary.md) Taihe FFI 一节 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `frameworks/ets/taihe/SelectionManager/idl/ohos.selectionInput.selectionManager.taihe` |
| 实现入口 | `frameworks/ets/taihe/SelectionManager/src`（含 ani_constructor.cpp、面板监听实现） |
| IPC接口码/协议 | 无（进程内） |
| 测试参考 | `test/xts` |

## 划词配置声明面（para / cfg / sa_profile）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 契约位置与解析方 | 系统参数：`etc/para/selection.para`（sys.selection.switch=on、sys.selection.trigger=ctrl、sys.selection.app=com.selection.selectionapplication/SelectionExtensionAbility、sys.selection.uid=-1）；DAC：`etc/para/selection.para.dac`（sys.selection. 前缀 sysselection:sysselection:0775）；服务cfg：`etc/init/selection_service.cfg`（进程 selection_service：uid/gid sysselection、secon u:r:selection_service:s0、apl system_basic、数据目录 /data/service/el1/public/selection_service）；sa_profile：`sa_profile/8500.json`（SA 8500、libselection_service.z.so、BootStartPhase、run-on-create false、auto-restart、start-on-demand：sys.selection.switch=on 与 usual.event.USER_SWITCHED、stop-on-demand：sys.selection.switch=off） |
| 声明对象 | 划词总开关、触发方式（ctrl/前端事件）、目标扩展应用与uid、服务进程安全属性、SA按需启停 |
| 使用者 | 产品配置方、服务部署方；解析方为 init（参数/cfg）、samgr（sa_profile）、本仓 SysSelectionConfigRepository（参数侧运行时读取） |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 契约语义 | sys.selection.switch=on 时 SA 8500 按需拉起（划词功能启用）；off 按需卸载；用户切换公共事件触发配置重载（参数+RDB双轨同步，见 [../knowledge/selectionfwk-Technology.md](../knowledge/selectionfwk-Technology.md) 配置双轨同步机制一节） |
| 典型调用流程 | 产品侧设参→param服务加载→samgr登记按需启停→划词发生拉起服务→配置变更经 SelectionConfigComparator 比对生效 |
| 前置条件 | 参数名/DAC前缀、cfg字段、sa_profile结构分别符合各解析方契约 |
| 后置状态 | 开关切换影响整个划词功能启停；扩展应用变更影响白名单校验结果 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | DAC 0775 sysselection:sysselection；弱化属主或放宽 DAC 属安全回归 |
| 错误码 | 配置非法时服务按默认值兜底并打日志（SELECTION_HILOG 族） |
| 线程与并发 | 参数变更通知经 param 订阅链路；重载在服务端串行处理 |
| 容量与配额 | 应用信息格式 bundleName/abilityName（`service/include/selection_common.h` ParseAppInfo 校验） |
| 稳定性等级 | 参数名与 DAC 前缀为产品契约；sa_profile 启停条件变更需与 init/samgr 行为联测 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | init 参数服务、samgr 按需启停机制（跨仓） |
| 下游影响 | SA 生命周期、扩展白名单、触发策略 |
| 平级关联 | [../knowledge/glossary.md](../knowledge/glossary.md) 划词配置（双轨持久化）与配置比较器两节 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `etc/para/selection.para`（参数面样例） |
| 实现入口 | `service/src/sys_selection_config_repository.cpp`（参数侧仓库）、`service/src/selection_config_comparator.cpp`（比对器）、`service/include/selection_config.h`（SelectionConfig/MemSelectionConfig） |
| IPC接口码/协议 | 无 |
| 测试参考 | `test/unittest/mock/sys_selection_config_repository_mock_test.cpp`、`test/unittest/selection_config_comparator_test.cpp` |
