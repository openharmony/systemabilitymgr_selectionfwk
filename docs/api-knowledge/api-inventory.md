# selectionfwk API清单

本模块全部对外API面的盘点。selectionfwk（划词服务，SA 8500）为中小型API面模块：共4类API面（A1/A2/A5/A8）、8个API组——一个inner-api客户端、一组SA IPC契约、面向划词扩展应用的NAPI/ETS/Taihe三层应用面、配置声明面。

> 源码基线：`36b5f97d72280d1dd964f7e3af4310f40290d1cc`（基线日期：2026-11-25）。
> 每组的契约详情见 [API实体知识](selectionfwk-Api.md)；本页只回答"有什么、给谁用、多稳定"。

## API分类总览

| API类别 | 覆盖内容（目录/头文件） | 主要消费者 | 稳定性 | 详细条目 |
|---|---|---|---|---|
| Inner API（C++ inner_kits，A1） | `interfaces/inner_kits/selection_client/include/selection_client.h`（libselection_client） | 系统内部服务（platformsdk面） | 符号清单冻结（versionscript 管控） | 见"各API面明细"第1节 |
| SA IPC接口（A2） | `interfaces/idl/ISelectionService.idl`、`interfaces/idl/ISelectionListener.idl` | 划词扩展进程、系统服务 | IDL两侧同步+SA ID跨仓登记 | 见"各API面明细"第2节 |
| NAPI / ArkTS / Taihe（A5） | `frameworks/js/napi`（selectionManager/selectionPanel/扩展三模块）、`frameworks/ets/ets`（ETS声明）、`frameworks/ets/taihe`（Taihe FFI） | 划词扩展应用（系统应用——跨仓 d.ts 标注 @systemapi [since 20-23]，三方不可见；@since 20 dynamic / 24 static） | 应用面契约（d.ts/声明文件随版本评审） | 见"各API面明细"第3节 |
| 配置声明格式（A8） | `etc/para/selection.para`(+dac)、`etc/init/selection_service.cfg`、`sa_profile/8500.json` | 产品配置/服务部署方 | 向后兼容约束 | 见"各API面明细"第4节 |

说明：`frameworks/native/selection_ability` 的面板原生接口是 NAPI/Taihe 的进程内底座，归入 A1 一并登记（第1节）。本模块无 A3 HDI、A4 C API、A6 DDK、A7 CLI 面，已裁剪（测试工具 `test/autotest` 为hdc设备脚本，非用户CLI）。

## 各API面明细

### 1. Inner API（C++）

| 头文件 | 库（BUILD.gn目标） | 接口组/类 | 用途一句话 | 条目 |
|---|---|---|---|---|
| `interfaces/inner_kits/selection_client/include/selection_client.h` | libselection_client（`interfaces/inner_kits/selection_client/BUILD.gn`，version_script与innerapi_tags见条目） | SelectionClient | 系统侧同步查询当前划词内容 | 划词内容查询客户端（SelectionClient） |
| `frameworks/native/selection_ability/include/selection_ability.h`（配 selection_panel.h、panel_info.h、panel_status_listener.h） | selection_ability（`frameworks/native/selection_ability/BUILD.gn`） | SelectionAbility / SelectionPanel | 划词面板创建/显隐/移动的原生底座 | 面板管理原生接口（SelectionAbility / SelectionPanel） |

bundle.json build.inner_kits 仅声明一条：selection_client（头文件 base 为 `interfaces/inner_kits/selection_client/include`）。

### 2. SA IPC接口（IDL）

| IDL文件 | SA | SA ID | 服务端实现 | 客户端形态 | 条目 |
|---|---|---|---|---|---|
| `interfaces/idl/ISelectionService.idl`（配回调 `interfaces/idl/ISelectionListener.idl`） | selection_service | 8500（登记于 `sa_profile/8500.json`；ID常量 SELECTION_FWK_SA_ID 定义于跨仓 samgr `system_ability_definition.h`） | `service/src/selection_service.cpp`（SelectionService : SystemAbility + SelectionServiceStub） | IDL生成 selection_service_proxy（源集 `interfaces/idl/BUILD.gn`）；系统侧另经 libselection_client 封装 | SA 8500 IPC契约（ISelectionService / ISelectionListener） |

sequenceable 数据类型定义于 `common/selection_data_inner.h`（SelectionInfoData / SelectionFocusChangeInfo），序列化字段序为跨进程契约。

### 3. NAPI / ArkTS / Taihe

| 产物（模块名/目标） | 源码位置 | 对应语言面 | 条目 |
|---|---|---|---|
| selectionInput.selectionManager（selectionmanager_napi） | `frameworks/js/napi/selection_ability` | ArkTS JS API | selectionManager JS模块（selectionInput.selectionManager） |
| selectionInput.SelectionPanel（selectionpanel_napi） | `frameworks/js/napi/selection_panel` | ArkTS JS API | selectionPanel JS模块（selectionInput.SelectionPanel） |
| @ohos.selectionInput.SelectionExtensionAbility / SelectionExtensionContext（ETS声明，selection_extension_ability_native 底座） | `frameworks/ets/ets`、`frameworks/native/selection_extension`、`frameworks/js/napi/selection_extension_ability` | ArkTS 扩展应用声明 | 划词扩展应用接入面（SelectionExtension / ETS声明） |
| selection_taihe_group（Taihe FFI，taihe_ffi_gen 生成） | `frameworks/ets/taihe/SelectionManager/idl/ohos.selectionInput.selectionManager.taihe`、`frameworks/ets/taihe/SelectionPanel/idl/ohos.selectionInput.SelectionPanel.taihe` | Taihe/ANI | Taihe FFI（ohos.selectionInput） |

### 4. 配置声明格式

| 格式 | 典型文件位置 | 声明对象 | 解析方 | 条目 |
|---|---|---|---|---|
| 系统参数 .para / .para.dac | `etc/para/selection.para`、`etc/para/selection.para.dac` | 划词开关/触发方式/扩展应用与uid参数及其DAC | param服务（init）+ 本仓 SysSelectionConfigRepository | 划词配置声明面（para / cfg / sa_profile） |
| 服务cfg（init格式） | `etc/init/selection_service.cfg` | selection_service 进程声明（uid/gid sysselection、secon、apl system_basic） | init | 划词配置声明面（para / cfg / sa_profile） |
| sa_profile JSON | `sa_profile/8500.json` | SA注册（8500、按需启停参数与公共事件） | samgr+init | 划词配置声明面（para / cfg / sa_profile） |

## 消费者视图

| API面 | 已知主要消费方 | 跨仓同步点（如有） |
|---|---|---|
| libselection_client（inner-api） | 需要读取划词内容的系统服务/系统应用（platformsdk面） | SA ID 8500（samgr `system_ability_definition.h`） |
| SA 8500 IPC契约 | 划词扩展应用进程（经生成proxy）、libselection_client | IDL方法与parcel字段序两侧同步再生成 |
| selectionManager / selectionPanel JS模块 | 划词扩展应用（系统应用，d.ts @systemapi） | 事件名与字段为应用面契约 |
| 扩展接入面（SelectionExtension） | 划词扩展应用（声明扩展，类型31） | AAFwk扩展框架（跨仓）；连接经 SelectionExtensionAbilityConnection |
| Taihe FFI | ANI/Taihe 应用形态 | taihe idl 与 ETS 声明同步维护 |
| para / cfg / sa_profile | 产品配置、服务部署 | 参数变更触发 SA 按需启停（init/samgr） |

## 稳定性与变更边界

- **符号清单冻结**：libselection_client 导出以 `interfaces/inner_kits/selection_client/selection_client.versionscript` 为界（仅 *SelectionClient*）；服务端以 `service/selection_service.map` 为界；NAPI 以 `frameworks/js/napi/selection_framework.map` 为界；插件库 `libselection_plugins_impl.z.so` 仅导出 extern "C" 显式可见符号（见 [../knowledge/glossary.md](../knowledge/glossary.md) 插件 so 一节）。
- **IPC契约冻结**：IDL 方法与 parcel 字段序（SelectionInfoData/SelectionFocusChangeInfo）跨版本兼容，方法只追加。
- **需跨仓同步**：SA ID 8500（samgr）；扩展接入依赖 AAFwk 扩展框架的连接语义。
- **应用面契约**：selectionManager/selectionPanel 的 on/off 事件名、SelectionInfo 字段名（JS侧）随版本评审；ETS 声明文件在仓内随代码同版本。
- **配置安全边界**：`etc/para/selection.para.dac` 的属主权限与扩展应用白名单（sys.selection.app/uid）为安全校验基线，弱化属安全回归。
