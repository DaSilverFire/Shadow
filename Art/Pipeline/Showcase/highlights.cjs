// Encode two short, silent excerpts of the 0.6.0 release films for GitHub.
// node highlights.cjs /path/to/downloads /path/to/output
const { spawnSync } = require('node:child_process')
const path = require('node:path')
const fs = require('node:fs')
const sharp = require('sharp')
const assert = require('node:assert/strict')
const [assets, out] = process.argv.slice(2)
sharp.concurrency(1)
sharp.cache(false)
async function excerpt(key, name, offset, seconds, still) {
  const w = 640, h = 360, fps = 20, count = seconds * fps
  const stride = w * h * 3
  const src = path.join(assets, 'Shadow-' + name + '.mp4')
  const args = ['-v','error','-threads','1','-nostdin','-ss',String(offset),'-i',src,
    '-an','-filter_threads','1','-vf','fps=20,scale=640:360:flags=lanczos,format=rgb24',
    '-frames:v',String(count),'-f','rawvideo','pipe:1']
  const result = spawnSync('ffmpeg', args, {maxBuffer:stride * count + 4096})
  assert.equal(result.status, 0, result.stderr.toString())
  const data = result.stdout
  assert.equal(data.length, stride * count)
  const frames = {width:w, height:h*count, pageHeight:h, channels:3}
  const dest = path.join(out,key + '.webp')
  await sharp(data,{raw:frames,limitInputPixels:false})
    .webp({quality:78,effort:4,loop:1,delay:Array(count).fill(1000/fps),smartSubsample:true})
    .toFile(dest)
  const meta = await sharp(dest,{animated:true}).metadata()
  assert.equal(meta.loop,1)
  assert.equal(meta.pageHeight,h)
  assert.equal(meta.delay.reduce((x,y)=>x+y,0),seconds*1000)
  await sharp(data.subarray(still*stride,(still+1)*stride),{raw:{width:w,height:h,channels:3}})
    .webp({quality:92}).toFile(path.join(out,key+'Still.webp'))
  console.log(key,meta.pages,fs.statSync(dest).size)
}
async function main() {
  fs.mkdirSync(out, {recursive:true})
  await excerpt('Room060','Living-Desktop', 3.6, 4.5, 52)
  await excerpt('Fold060','Wallpaper', .4, 4.5, 23)
}
main().catch(err=>{console.error(err);process.exitCode=1})
