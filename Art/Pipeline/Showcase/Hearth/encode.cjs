const assert = require('node:assert/strict')
const fs = require('node:fs/promises')
const path = require('node:path')
const sharp = require('sharp')
const [input, output] = process.argv.slice(2)

sharp.concurrency(1)
sharp.cache(false)

async function animate(prefix, name) {
  const count = 96
  const file = i => path.join(input, prefix + '-' + String(i).padStart(3, '0') + '.png')
  const {width, height} = await sharp(file(0)).metadata()
  const stride = width * height * 4
  const data = Buffer.allocUnsafe(stride * count)
  for (let i = 0; i < count; ++i) {
    const frame = await sharp(file(i)).ensureAlpha().raw().toBuffer()
    assert.equal(frame.length, stride)
    frame.copy(data, i * stride)
  }
  const out = path.join(output, name + '.webp')
  const duration = Array.from({length: count}, (_, i) =>
    Math.round((i + 1) * 1000 / 24) - Math.round(i * 1000 / 24))
  const raw = {width, height: height * count, pageHeight: height, channels: 4}
  await sharp(data, {raw, limitInputPixels: false})
    .webp({quality: 87, alphaQuality: 100, effort: 4, loop: 1, delay: duration, smartSubsample: true})
    .toFile(out)
  const meta = await sharp(out, {animated: true}).metadata()
  assert.equal(meta.width, width)
  assert.equal(meta.pageHeight, height)
  assert.equal(meta.pages, count)
  assert.equal(meta.loop, 1)
  assert.equal(meta.delay.reduce((a,b) => a+b,0), 4000)
  console.log(name, width, height, meta.pages, 'frames', (await fs.stat(out)).size, 'bytes')
  await sharp(file(count-1)).webp({quality: 97, effort: 5, smartSubsample: true})
    .toFile(path.join(output, name + 'Still.webp'))
}
async function main() {
  await fs.mkdir(output, {recursive: true})
  await animate('Desk', 'Hearth060')
  await animate('Phone', 'Pocket060')
}
main().catch(error => { console.error(error); process.exitCode = 1 })
