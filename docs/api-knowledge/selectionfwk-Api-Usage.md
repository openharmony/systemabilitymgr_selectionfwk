# selectionfwk API场景用法

面向SDD需求开发的场景知识：**需求场景 → API组合 → 用法骨架 → 约束检查点**。每节回答"要做X需求，用哪些API、怎么组合、坑在哪"。场景选取标准：SDD需求开发中反复出现的调用模式（扩展应用接入、内容查询、配置变更）。

> 源码基线：`36b5f97d72280d1dd964f7e3af4310f40290d1cc`（基线日期：2026-11-25）。
> 单API契约见 [API实体知识](selectionfwk-Api.md)；新增API规范见 [api-conventions.md](api-conventions.md)。

## 场景：作为划词扩展应用订阅划词并弹出菜单面板

| 子维度 | 内容 |
|---|---|
| 需求描述 | 扩展应用需要在用户划词后收到事件并弹出候选操作面板。SDD设计先确定三件事：应用是否已登记为划词扩展（sys.selection.app）、订阅粒度（划词事件与焦点事件是否都订）、面板类型（MENU_PANEL/MAIN_PANEL） |
| 涉及API | [API实体知识](selectionfwk-Api.md) selectionManager JS模块（on/off/getSelectionContent/createPanel/destroyPanel）+ 面板实例方法（setUiContent/show/hide/startMoving/moveTo/on/off）；类型经 selectionPanel JS模块导入（PanelInfo/PanelType）；事件数据字段见 SA 8500 IPC契约组 |
| 用法骨架 | 经 selectionPanel 模块导入类型→selectionManager.on('selectionCompleted')→回调内读SelectionInfo→createPanel(context, panelInfo)创建面板（Promise）→实例方法设置内容并显示→结束时destroyPanel并off退订 |
| 约束检查点 | 调用方uid必须在白名单（sys.selection.uid/app，服务端SelectionAppValidator校验）；回调内禁阻塞（服务端事件线程派发）；事件名仅允许 'selectionCompleted'（面板实例为 'destroyed'/'hidden'，`common/event_checker.cpp` 白名单校验，非法名直接订阅失败）；MENU_PANEL/MAIN_PANEL同类型单实例（重复create返回ERROR_INVALID_OPERATION）；destroyPanel 后再操作得 ERROR_PANEL_DESTROYED；createPanel 需传入 context 且返回 Promise；退出前off退订 |
| 常见错误 | 未登记的普通应用调用on被拒→根因：uid白名单不匹配→正确做法：先走产品配置登记扩展应用；面板未销毁就退出进程→窗口泄漏→正确做法：监听destroyed后清理 |

```ts
import { PanelInfo, PanelType } from '@ohos.selectionInput.SelectionPanel'; // 本模块仅类型/常量
import selectionManager from '@ohos.selectionInput.selectionManager';

const onCompleted = (info) => {
    // info: selectionType(1移动/2双击/3三击)、8坐标、displayID、windowId、bundleName
    const panelInfo: PanelInfo = { panelType: PanelType.MENU_PANEL,
                                   x: info.startDisplayX, y: info.endDisplayY,
                                   width: 240, height: 160 };
    selectionManager.createPanel(context, panelInfo).then((panel) => {
        // 面板实例方法：setUiContent / show / hide / startMoving / moveTo…
        // 面板实例事件：'destroyed' / 'hidden'
        // 结束时：await selectionManager.destroyPanel(panel);
    });
};
selectionManager.on('selectionCompleted', onCompleted);
// 退出前
selectionManager.off('selectionCompleted', onCompleted);
```

## 场景：系统服务侧查询当前划词内容

| 子维度 | 内容 |
|---|---|
| 需求描述 | 系统内业务（如搜索增强、翻译类系统应用）需要读取用户当前划词文本。SDD设计先确定：调用方身份（须为系统侧platformsdk消费方）、取词时机（划词完成事件链路之后）、文本用途与脱敏责任 |
| 涉及API | [API实体知识](selectionfwk-Api.md) 划词内容查询客户端（SelectionClient）→ GetInstance().GetSelectionContent |
| 用法骨架 | 单例获取→同步调用→按ErrorCode分支→成功处理文本 |
| 约束检查点 | 返回0才有有效文本；ERROR_SELECTION_SERVICE 表示SA 8500不可达（未按需拉起或正在卸载）——重试节奏由调用方自定（毫秒级退避为文档建议，源码未提供该场景常量约束）；取词受服务端时序flag约束（划词事件链路未完成时取不到最新内容）；文本长度受剪贴板链路 2000 字符上限；结果属用户内容，勿落普通日志 |
| 常见错误 | 把非0返回当成功空串→文本与错误混淆→正确做法：先判返回码再用string；在划词事件前抢跑调用→取到旧值→正确做法：先订阅划词事件，回调后再取词 |

```cpp
#include "selection_client.h"

std::string content;
int32_t ret = SelectionClient::GetInstance().GetSelectionContent(content);
if (ret == ErrorCode::NO_ERROR) {
    // 使用 content
} else if (ret == ErrorCode::ERROR_SELECTION_SERVICE) {
    // SA不可达：按需等待后重试或降级
}
```

## 场景：接入/替换划词扩展应用

| 子维度 | 内容 |
|---|---|
| 需求描述 | 新扩展应用（替代默认 com.selection.selectionapplication/SelectionExtensionAbility）接入划词呈现。SDD设计先确定：应用声明（module.json5 扩展类型）、产品配置（sys.selection.app 与 sys.selection.uid 双参数同步）、连接生命周期 |
| 涉及API | [API实体知识](selectionfwk-Api.md) 划词扩展应用接入面（SelectionExtension / ETS声明）；配置见 划词配置声明面组 |
| 用法骨架 | 应用声明 SelectionExtensionAbility 扩展→产品配置 sys.selection.app=bundleName/abilityName 与 sys.selection.uid→划词触发时服务端连接拉起→进程内 selectionManager 订阅生效 |
| 约束检查点 | 扩展类型编号31为跨仓契约（勿自行改动）；app参数格式 bundleName/abilityName（ParseAppInfo 校验，`service/include/selection_common.h`）；uid 参数与实际运行uid不匹配则校验拒绝；替换配置需产品侧同步 RDB 与参数双轨（配置比较器逻辑，变更后以 USER_SWITCHED/开关事件重载验证）；服务 apl system_basic 之上的应用签名要求按扩展框架 |
| 常见错误 | 只改 sys.selection.app 未同步 uid→校验仍拒→正确做法：两参数成对配置；扩展进程反复被杀→检查 auto-restart 与按需启停链路（`sa_profile/8500.json`） |

```bash
# 产品参数配置（示例）
param set sys.selection.app "com.example.myselector/MySelectionExtensionAbility"
param set sys.selection.uid <运行uid>   # 与 app 成对
param get sys.selection.switch          # 确认开关为 on
```

## 场景：产品调整划词开关与触发策略

| 子维度 | 内容 |
|---|---|
| 需求描述 | 产品需要启停划词功能或切换触发方式（ctrl组合键触发/即刻触发）。SDD设计先确定：目标形态参数来源（产品para还是运行时设置）、启停依赖链（sa_profile按需启停）、用户切换场景 |
| 涉及API | [API实体知识](selectionfwk-Api.md) 划词配置声明面（para / cfg / sa_profile）；关联机制见 [../knowledge/selectionfwk-Technology.md](../knowledge/selectionfwk-Technology.md) SA 8500 按需生命周期一节 |
| 用法骨架 | 修改产品para（sys.selection.trigger=ctrl 或 immediate）→开关 off/on 切换→验证 SA 按需卸载/拉起→USER_SWITCHED 场景回归 |
| 约束检查点 | switch=off 触发 SA 按需卸载（面板与订阅随进程回收）；trigger 取值 ctrl/immediate（输入状态机语义，见 划词识别状态机一节）；DAC 前缀 sys.selection. 属主 sysselection 勿放宽；cfg/sa_profile 字段变更需与 init、samgr 联测（启动期与按需两种路径）；事件域 SELECTIONFWK 的 SELECTION_PROCESS_ABNORMAL 可观测异常启停（`hisysevent-SELECTIONFWK.yaml`） |
| 常见错误 | 只看开关参数未观测实际SA状态→误判生效→正确做法：以 samgr 查询或 SELECTIONFWK 事件验证；产品裁剪时遗留 USER_SWITCHED 启停条件→用户切换后行为不一致→正确做法：裁剪清单包含 sa_profile 全部启停项 |

```bash
# 验证清单
param get sys.selection.switch     # on / off
param get sys.selection.trigger    # ctrl / immediate
hidumper -s 8500                   # SA 状态与dump（Dump经服务端实现）
```
