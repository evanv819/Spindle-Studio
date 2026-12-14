const {chromium}=require('playwright-core'),fs=require('fs'),assert=require('assert').strict,os=require('os');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME,headless:true});
 try{
 const p=await browser.newPage({viewport:{width:1250,height:940},reducedMotion:'reduce'}); p.setDefaultTimeout(3500);
 const errors=[];p.on('pageerror',e=>errors.push(e.message));
 await p.goto('file://'+process.cwd()+'/web/index.html');
 await p.waitForSelector('#track');
 for (let [name,width,height] of [['studio-web',1250,940],['studio-phone',390,844],['narrow',320,790]]){
 await p.setViewportSize({width,height});
 await p.screenshot({path:process.cwd()+'/docs/'+name+'.png',fullPage:true});
 console.log(name,await p.evaluate(()=>[document.body.scrollWidth,document.body.scrollHeight]));
 assert(await p.evaluate(()=>document.body.scrollWidth<=innerWidth));
 }
 await p.click('[aria-label="Iris"]');await p.click('#layouts [data-id="2"]');await p.selectOption('#idle','30');
 await p.click('#apply');await p.waitForTimeout(100);assert.equal(await p.textContent('#feedback'),'Preview updated');
 await p.setViewportSize({width:1100,height:800});
 const state={linked:true,playing:true,position:93,duration:234,art:100,title:'Studio test',artist:'Local',theme:5,layout:0,light:60,rpm:15,idle:60,h24:0,zone:0,celsius:0,accent:0xff8879,place:'',lat:0,lon:0,battery:82,mv:4003};
 let updates=0;
 await p.route('**/*',async r=>{
  const request=r.request(),url=new URL(request.url());
  if(url.hostname==='geocoding-api.open-meteo.com')return r.fulfill({json:{results:[{name:'Madrid',latitude:40.42,longitude:-3.7,country:'Spain'}]}});
  if(url.pathname==='/')return r.fulfill({contentType:'text/html',path:process.cwd()+'/web/index.html'});
  if(request.headers()['x-spindle-code']!=='123456')return r.fulfill({status:401,body:'{}'});
  if(url.pathname==='/cover')return r.fulfill({contentType:'application/octet-stream',body:Buffer.alloc(116*116*2,89)});
  if(request.method()==='POST'){Object.assign(state,request.postDataJSON());updates++;return r.fulfill({json:{accepted:true}})}
  return r.fulfill({json:state});
 });
 await p.goto('http://spindle.test/');
 await p.fill('#pin','123457');await p.click('#gate button');await p.waitForSelector('#authError:not(:empty)');
 await p.fill('#pin','123456');await p.click('#gate button');await p.waitForSelector('#track');await p.waitForTimeout(200);
 assert.equal(await p.textContent('#track'),'Studio test');
 await p.click('#weather');await p.fill('#city','Madrid');await p.click('#search button');await p.click('#results button');
 await p.click('[aria-label="Evergreen"]');await p.click('#layouts [data-id="1"]');await p.selectOption('#idle','30');
 await p.focus('#rpm');await p.keyboard.press('ArrowRight');await p.click('#apply');
 await p.waitForTimeout(750);assert.equal(updates,1);assert.equal(state.rpm,16);assert.equal(state.theme,0);assert.equal(state.layout,1);assert.equal(state.lat,4042);assert.equal(state.idle,30);
 await p.click('#forget');await p.waitForSelector('#gate');assert.deepEqual(errors,[]);
 console.log('PASS pairing, status, RGB565 endpoint, controls, weather, POST, disconnect');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
