# selectionfwk API设计与变更约束

新增或修改本模块API前必读。本页是**API层面的模块铁律**；通用编码约束见 [../knowledge/coding-standards.md](../knowledge/coding-standards.md)，不重复。

> 源码基线：`36b5f97d72280d1dd964f7e3af4310f40290d1cc`（基线日期：2026-11-25）。
> 本页规则必须从当前代码/构建配置中核实得出；社区通用规范仅在与本仓实际一致时引用。

## 命名与风格

- 命名空间与类名前缀：OHOS::SelectionFwk 下统一 Selection 前缀（SelectionAbility/SelectionPanel/SelectionService 等）；**例外**：SelectionClient 定义于全局作用域（`interfaces/inner_kits/selection_client/include/selection_client.h` 无 namespace 包裹，调用写法为 SelectionClient::GetInstance()）。NAPI 模块名 `selectionInput.*` 前缀（selectionManager / SelectionPanel）；参数前缀 `sys.selection.`；日志宏 SELECTION_HILOG*（`utils/include/selection_log.h`）。
- 头文件放置：对外C++承诺只在 `interfaces/inner_kits/selection_client/include`（bundle.json build.inner_kits 唯一条目，innerapi_tags platformsdk）；原生框架面在 `frameworks/native`；应用声明在 `frameworks/ets/ets`；IDL 契约在 `interfaces/idl`——服务内部头不得移入 inner_kits。
- 导出即登记：libselection_client 新导出符号须同步 `interfaces/inner_kits/selection_client/selection_client.versionscript`（当前仅 *SelectionClient*，追加即扩面，需 platformsdk 评审）；服务端导出受 `service/selection_service.map` 约束；NAPI 导出受 `frameworks/js/napi/selection_framework.map` 约束；插件库 `service/plugins` 仅 extern "C" 显式导出。

## 错误码

- 唯一错误码定义点：`utils/include/selection_log.h` 的 ErrorCode 枚举（NO_ERROR 0、ERROR_PARAMETER_CHECK_FAILED、ERROR_SELECTION_SERVICE、ERROR_PANEL_DESTROYED、ERROR_INVALID_OPERATION），枚举无显式赋值——**只允许尾部追加，禁止重排或中间插入**；禁止在新代码发明独立错误码。
- 应用面（NAPI/ETS/Taihe）以 BusinessError.code 承接同枚举值；新增码需同步映射与文档。

## 权限与安全

- 调用方校验：服务端 SelectionAppValidator 以 sys.selection.app 与 sys.selection.uid 双参数为白名单（`service/src/selection_app_validator.cpp`）——校验逻辑不得弱化；新增订阅入口必须复用该校验。
- 服务进程安全属性：uid/gid sysselection、SELinux 域 u:r:selection_service:s0、apl system_basic（`etc/init/selection_service.cfg`）；`etc/para/selection.para.dac`（sys.selection. sysselection:sysselection:0775）为参数面基线，弱化属安全回归。
- 划词内容为用户数据：结果与事件字段不得落普通日志（SELECTION_HILOG 输出须走 `%{public}` 显式标注，敏感字段用 `%{private}`）。

## 兼容性与版本

- **IPC契约冻结**：IDL 方法（`interfaces/idl/ISelectionService.idl`、`ISelectionListener.idl`）只追加不删改重排；parcel 字段序（`common/selection_data_inner.h` SelectionInfoData/SelectionFocusChangeInfo）为线上格式，字段变更只能尾部追加且需旧版本兼容评审。
- **SA ID 跨仓同步**：8500 常量 SELECTION_FWK_SA_ID 登记于 samgr `system_ability_definition.h`（跨仓）与本仓 `sa_profile/8500.json`——新增/变更需两侧同步；按需启停条件（switch=on、USER_SWITCHED）属产品可见行为，变更需与 init/samgr 联测。
- **应用面契约**：selectionManager/selectionPanel 的模块名（selectionInput.selectionManager / selectionInput.SelectionPanel，见各自 napi 模块注册文件）与事件字段名（`frameworks/js/napi/selection_ability/js_selection_engine_setting.cpp` 绑定表）为应用兼容面，随版本评审；ETS 声明（`frameworks/ets/ets`）与 Taihe IDL（`frameworks/ets/taihe`）同版本同步维护，字段两处一致。
- **按需启停行为**：sys.selection.switch off→SA 卸载、on→拉起；auto-restart、BootStartPhase 等字段变更影响开机与稳定性时序，需专项评审。

## syscap与产品适配

- 特性开关集中于 `selection_service.gni`（declare_args，如 word_selection_feature_test_one）——新增开关走 gni 而非 BUILD.gn 散布；默认值归产品配置管。
- 应用侧形态差异（JS/ETS/Taihe）共享原生底座（`frameworks/native`）：原生层结构性变更须三处语言面同步编译验证。

## DFX要求

- hisysevent：事件域 SELECTIONFWK，事件定义以 `hisysevent-SELECTIONFWK.yaml` 为准（SELECTION_PROCESS_ABNORMAL、SELECTION_STATISTIC）；新增关键路径事件先登记 yaml。
- hiappevent：应用侧 API 行为经 `hiappevent_agent/selection_api_event_reporter.cpp` 上报。
- hitrace：跨进程调用链打点经 `common/selectionmethod_trace.cpp`；dump 能力经服务端 Dump 实现（`service/src/selection_service.cpp`）。

## 变更检查清单

### 新增API

- [ ] 声明位置符合"命名与风格"规则；归入 Selection/Input 前缀与对应目录分区
- [ ] 符号已登记对应导出清单（versionscript / selection_service.map / selection_framework.map / 插件 extern "C"）
- [ ] 错误码已在 `utils/include/selection_log.h` ErrorCode 枚举尾部追加（或复用既有码）
- [ ] 应用面新增接口：ETS 声明、Taihe idl、NAPI 绑定三处同步；事件名与字段名评审
- [ ] 模块特有同步点已核对：SA ID 8500 双处登记、parcel 字段序、sys.selection.* 参数与DAC、按需启停联测
- [ ] 单测/接口测试已新增（`test/unittest` 对应目标；IPC 入口配 `test/fuzztest`；设备场景配 `test/autotest`）
- [ ] [api-inventory.md](api-inventory.md) 与 [selectionfwk-Api.md](selectionfwk-Api.md) 已同步新条目

### 修改API

- [ ] 签名/语义/返回值变化的影响域已核对（消费者视图；platformsdk 面与应用面）
- [ ] 兼容性评估完成（IDL 两侧 proxy/stub 再生成、parcel 字段序、应用面事件契约）
- [ ] ErrorCode/枚举仅尾部追加
- [ ] 三处语言面（JS/ETS/Taihe）与原生底座同步验证
- [ ] 相关知识条目已更新到新语义（本目录与 [../knowledge/](../knowledge/) 对应文档）

### 删除/废弃API

- [ ] 消费方已确认（inner-api 面全树检索 + 应用面公告）；deprecated 标注与替代说明已给出
- [ ] versionscript/map 条目与代码删除**同一合入**
- [ ] [api-inventory.md](api-inventory.md) 稳定性边界声明未违反（SA 启停契约与参数面无残留）
