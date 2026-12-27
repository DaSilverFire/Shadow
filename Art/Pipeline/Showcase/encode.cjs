// Encode the original live renders. Work offline once sharp has been installed.
const assert = require('node:assert/strict')
const path = require('node:path')
const fs = require('node:fs/promises')
const sharp = require('sharp')
const [frames, output] = process.argv.slice(2)
const count = 84
const delay = [...Array(count)].map((_, i) =>
  Math.round((i + 1) * 1000 / 24) - Math.round(i * 1000 / 24))
sharp.concurrency(2)
sharp.cache(false)

async function cover(name) {
  const frame = i => path.join(frames, name + '-' + String(i).padStart(3, '0') + '.png')
  const {width, height} = await sharp(frame(0)).metadata()
  const stride = width * height * 4
  const rgba = Buffer.allocUnsafe(stride * count)
  for (let i = 0; i < count; i++) {
    const data = await sharp(frame(i)).ensureAlpha().raw().toBuffer()
    assert.equal(data.length, stride)
    data.copy(rgba, i * stride)
  }
  const raw = {width, height: height * count, pageHeight: height, channels: 4}
  const file = path.join(output, name + '.webp')
  await sharp(rgba, {raw, limitInputPixels: false})
    .webp({quality: 93, alphaQuality: 100, effort: 4, loop: 1, delay, smartSubsample: true})
    .toFile(file)
  const m = await sharp(file, {animated: true}).metadata()
  assert.equal(m.pages, count)
  assert.equal(m.loop, 1)
  assert.equal(m.pageHeight, height)
  assert.equal(m.width, width)
  assert.equal(m.delay.reduce((a,b) => a+b,0), 3500)
  console.log(name, m.pages, 'frames', (await fs.stat(file)).size, 'bytes')
  await sharp(frame(count - 1)).webp({quality: 97, smartSubsample: true, effort: 5})
    .toFile(path.join(output, name + 'Still.webp'))
}

async function publish() {
  await fs.mkdir(output, {recursive:true})
  for (const name of ['Moon','Pocket']) await cover(name)
  for (const name of ['Grove','Meadow']) {
    await sharp(path.join(frames, name + '.png'))
      .webp({quality: 96, alphaQuality: 100, smartSubsample:true, effort:5})
      .toFile(path.join(output, name + '.webp'))
  }
  for (const name of ['Mac.png','Windows.png']) {
    await fs.copyFile(path.join(frames, name), path.join(output, name))
  }
}
publish().catch(error => { console.error(error); process.exitCode = 1 })
