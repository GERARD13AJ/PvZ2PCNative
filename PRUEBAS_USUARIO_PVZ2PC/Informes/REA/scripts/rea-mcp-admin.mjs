import process from "node:process";
import { Client } from "file:///home/gerard/.local/opt/rea-pvz2/node_modules/@modelcontextprotocol/client/dist/index.mjs";
import { StdioClientTransport } from "file:///home/gerard/.local/opt/rea-pvz2/node_modules/@modelcontextprotocol/client/dist/stdio.mjs";
const env={...process.env,GHIDRA_INSTALL_DIR:"/home/gerard/.local/opt/ghidra_12.1.4_PUBLIC",JAVA_HOME:"/home/gerard/.local/opt/jdk-25",PATH:"/home/gerard/.local/bin:/home/gerard/.local/opt/jdk-25/bin:/usr/bin:/bin"};
const transport=new StdioClientTransport({command:"/home/gerard/.local/bin/node",args:["/home/gerard/.local/opt/rea-pvz2/node_modules/rea-agents/scripts/rea.mjs","--mcp"],env});
const client=new Client({name:"pvz2-rea-admin",version:"1.0.0"});
try{
 await client.connect(transport);
 const list=await client.listTools();
 for(const name of ["open_binary","binary_overview","analyze_function","procedure_pseudo_code","procedure_assembly","procedure_callers","procedure_callees"]){
  const t=list.tools.find(x=>x.name===name);
  if(t)process.stdout.write(JSON.stringify({name,description:t.description,inputSchema:t.inputSchema},null,2)+"\n");
 }
}finally{await client.close().catch(()=>{});}
