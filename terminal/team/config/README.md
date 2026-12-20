# Team Config

真实运行配置不提交。

首次本地配置：

```powershell
Copy-Item .\config.example.json .\config.json
python .\tools\release\check_example_config.py .\config.json
```

修改原则：

- 公开示例只使用回环地址；
- 现场 IP、身份、路径和密钥只存在本机 `config.json`；
- 不改官方示例来写死某队网络；
- 每次现场配置变更记录在当天工作日志；
- 构建和打包前检查实际加载的配置文件。
