# selectionfwk API知识库

面向SDD需求开发的API知识导航，回答四类问题：本模块**提供哪些API**、每个API的**契约与约束**、典型需求场景**如何组合API**、新增/修改API要遵守**什么规范**。模块内部实现机制见兄弟目录 [knowledge/](../knowledge/) ——两者互补：knowledge解释"内部怎么实现"，本目录解释"API怎么用、怎么改"。

> 源码基线：`36b5f97d72280d1dd964f7e3af4310f40290d1cc`（基线日期：2026-11-25）。
> 代码路径均相对仓根解析；文档与源码冲突时以源码为准，并应同步更新本目录文档。

## 按问题路由

| 问题 | 先读 |
|---|---|
| 本模块对外有哪些API面？各面的消费者与稳定性？ | [API清单](api-inventory.md) |
| 某个API的签名、语义、错误码、线程与权限约束？ | [API实体知识](selectionfwk-Api.md) |
| 一类需求场景应组合哪些API？用法骨架是什么？ | [API场景用法](selectionfwk-Api-Usage.md) |
| 新增/修改API的命名、错误码、兼容性与评审要求？ | [API设计与变更约束](api-conventions.md) |

## 领域速查（本模块特点）

- selectionfwk 是划词服务（SA 8500，selection_service 进程）：API面呈"一内两外"——系统侧一个 inner-api 客户端（libselection_client），应用侧 NAPI/ETS/Taihe 三语言面（selectionManager / selectionPanel / 扩展声明）。
- 导出真值四份：inner-api 的 `interfaces/inner_kits/selection_client/selection_client.versionscript`、服务端 `service/selection_service.map`、NAPI `frameworks/js/napi/selection_framework.map`、插件库 extern "C" 白名单。
- IPC契约冻结点：IDL 方法与 `common/selection_data_inner.h` 的 parcel 字段序；SA ID 8500 跨仓登记于 samgr。
- 安全基线：SelectionAppValidator 白名单（sys.selection.app/uid）+ 参数 DAC + SELinux 域；划词内容为用户数据。

## 与其余知识的关系

| 依赖 | 说明 |
|---|---|
| [docs/knowledge/](../knowledge/) | 六文档代码知识库（业务背景/架构/实体/机制/术语/编码铁律）；本目录涉及其术语时直接链接，不重复定义 |
| AGENTS.md | 代码修改的路由入口；本目录可作为其"知识路由"的api-knowledge补充章节 |
| bundle.json | build.inner_kits 声明 selection_client（唯一条目）；清单以 interfaces 实际目录为准，声明与目录不一致时注明差异 |

## 维护规则

- **变更同步**：新增/修改/删除API（头文件、IDL、parcel 字段、NAPI 事件、配置契约）的代码合入时，同步更新对应条目；[API清单](api-inventory.md)每个大版本后复查一次。
- **基线更新**：整目录重新生成时刷新源码基线与生成日期。
- **禁止编造**：所有条目必须落到真实代码路径；无法定位来源的写"待核实"并说明原因，不得臆测。
