import process from "node:process";
import {spawnSync} from "node:child_process";
import {readdir,stat,writeFile} from "node:fs/promises";
import {Client} from "file:///home/gerard/.local/opt/rea-pvz2/node_modules/@modelcontextprotocol/client/dist/index.mjs";
import {StdioClientTransport} from "file:///home/gerard/.local/opt/rea-pvz2/node_modules/@modelcontextprotocol/client/dist/stdio.mjs";

const target="/mnt/c/Users/mark1/AppData/Local/PVZ2PCNative/GameVersions/cac41c9be6a788c85e2790034fcdc2ebcfe77ed938fd491a5e082adaed176a5b/libPVZ2.so";
const output="/mnt/c/Users/mark1/Desktop/pvz 2 = pc/PRUEBAS_USUARIO_PVZ2PC/Informes/REA/rea_targeted_analysis_2026-11-08.json";
const env={
  ...process.env,
  GHIDRA_INSTALL_DIR:"/home/gerard/.local/opt/ghidra_12.1.4_PUBLIC",
  JAVA_HOME:"/home/gerard/.local/opt/jdk-25",
  PATH:"/home/gerard/.local/bin:/home/gerard/.local/opt/jdk-25/bin:/usr/bin:/bin",
};
const transport=new StdioClientTransport({
  command:"/home/gerard/.local/bin/node",
  args:["/home/gerard/.local/opt/rea-pvz2/node_modules/rea-agents/scripts/rea.mjs","--mcp"],
  env,
});
const client=new Client({name:"pvz2-rea-investigation",version:"1.0.0"});
const records={started_at:new Date().toISOString(),target,provider:"ghidra",settings:null,open_binary:null,ghidra_wait:[],binary_overview:null,functions:[],errors:[]};
const save=async()=>writeFile(output,JSON.stringify(records,null,2),"utf8");
const wait=(ms)=>new Promise(resolve=>setTimeout(resolve,ms));
function ownGhidraProcesses(){
  const p=spawnSync("ps",["-eo","pid,etime,pcpu,pmem,stat,args"],{encoding:"utf8"});
  if(p.status!==0)return [];
  return p.stdout.split("\n").filter(line=>
    line.includes("ghidra.Ghidra") &&
    line.includes("/home/gerard/.local/opt/ghidra_12.1.4_PUBLIC/")
  ).map(line=>line.trim());
}
try{
  await client.connect(transport);

  const settings=await client.callTool({
    name:"update_analysis_settings",
    arguments:{changes:[
      {setting:"ghidra.startup_timeout_ms",action:"set",value:900000},
      {setting:"ghidra.decompile_timeout_seconds",action:"set",value:600}
    ]}
  },{timeout:30000});
  records.settings=settings.structuredContent??settings;
  await save();

  process.stdout.write("OPEN_BINARY_STARTED\n");
  const opened=await client.callTool({
    name:"open_binary",
    arguments:{path:target,provider_id:"ghidra"}
  },{timeout:960000,resetTimeoutOnProgress:true,maxTotalTimeout:960000});
  records.open_binary=opened.structuredContent??opened;
  await save();
  process.stdout.write("OPEN_BINARY_COMPLETED\n");

  let stable=0;
  const maxPolls=50; // 15 minutes at 18 seconds per poll
  for(let i=0;i<maxPolls;i++){
    const procs=ownGhidraProcesses();
    records.ghidra_wait.push({poll:i+1,time:new Date().toISOString(),processes:procs});
    await save();
    process.stdout.write("GHIDRA_ANALYSIS_POLL "+(i+1)+"/"+maxPolls+" processes="+procs.length+"\n");
    if(procs.length===0){
      if(i>0)break;
    }else{
      const cpuValues=procs.map(line=>{
        const match=line.match(/^\s*\d+\s+\S+\s+([0-9.]+)/);
        return match?Number(match[1]):100;
      });
      if(cpuValues.every(cpu=>cpu<3))stable++; else stable=0;
      if(stable>=3)break;
    }
    await wait(18000);
  }

  process.stdout.write("BINARY_OVERVIEW_STARTED\n");
  const overview=await client.callTool({name:"binary_overview",arguments:{}},{
    timeout:900000,resetTimeoutOnProgress:true,maxTotalTimeout:900000
  });
  records.binary_overview=overview.structuredContent??overview;
  await save();
  process.stdout.write("BINARY_OVERVIEW_COMPLETED\n");

  const procedures=[
    "0x02334234",
    "0x00750b1c",
    "0x0085568c",
    "0x0217785c",
    "0x01fc6bf4",
    "0x01fc9a7c",
    "0x01ffc1c8",
  ];
  for(const procedure of procedures){
    try{
      process.stdout.write("ANALYZE_FUNCTION_STARTED "+procedure+"\n");
      const result=await client.callTool({
        name:"analyze_function",
        arguments:{procedure,detail:"complete"}
      },{timeout:300000,resetTimeoutOnProgress:true,maxTotalTimeout:300000});
      records.functions.push({procedure,result:result.structuredContent??result});
      await save();
      process.stdout.write("ANALYZE_FUNCTION_COMPLETED "+procedure+"\n");
    }catch(error){
      records.errors.push({procedure,error:String(error)});
      await save();
      process.stdout.write("ANALYZE_FUNCTION_FAILED "+procedure+" "+String(error)+"\n");
    }
  }

  try{
    const closed=await client.callTool({
      name:"close_binary",
      arguments:{snapshot_path:"/home/gerard/.local/share/rea-pvz2/libpvz2-13.5.2-ghidra.snapshot",overwrite:true}
    },{timeout:300000,resetTimeoutOnProgress:true});
    records.close_binary=closed.structuredContent??closed;
  }catch(error){
    records.errors.push({stage:"close_binary",error:String(error)});
  }
}catch(error){
  records.errors.push({stage:"top-level",error:String(error)});
  process.stdout.write("REA_INVESTIGATION_FAILED "+String(error)+"\n");
}finally{
  records.finished_at=new Date().toISOString();
  await save();
  process.stdout.write("RESULT_SAVED "+output+" functions="+records.functions.length+" errors="+records.errors.length+"\n");
  await client.close().catch(()=>{});
}
