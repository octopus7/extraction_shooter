'use strict';
const byId = id => document.getElementById(id);
const feed = byId('feed'), next = byId('next'), note = byId('note');
const detail = byId('detail'), zoom = byId('zoom'), versions = byId('versions');
const query = new URLSearchParams(location.search);
const filter = query.get('v');
const day = 86400000;
const format = new Intl.DateTimeFormat(undefined, {dateStyle:'medium',timeStyle:'short'});
const relative = new Intl.RelativeTimeFormat(undefined);
let releases = [], releaseIndex = 0, pending = [], loading = false, retry = false;
let first = true, lastScroll = 0;
const loaded = new Map();

function element(tag, text, className) {
  const node = document.createElement(tag);
  if (text) node.textContent = text;
  if (className) node.className = className;
  return node;
}
async function json(file) {
  const response = await fetch('./' + file + '.json', {cache:'no-store'});
  if (!response.ok) throw new Error(file);
  return response.json();
}
function stamp(node) {
  const date = new Date(node.dateTime);
  const ms = Date.now() - date;
  node.title = format.format(date);
  node.textContent = ms < 0 || ms >= day ? node.title :
    ms < 60000 ? '방금 전' : ms < 3600000 ? relative.format(-Math.floor(ms/60000),'minute') :
    relative.format(-Math.floor(ms/3600000),'hour');
}
setInterval(() => document.querySelectorAll('time').forEach(stamp), 30000);
function metadata(post) {
  const row = element('div', '', 'meta');
  const badge = element('b',post.category);
  badge.dataset.kind = post.category;
  const time = element('time');
  time.dateTime = post.at;
  stamp(time);
  row.append(element('span','v' + post.version),badge,time);
  return row;
}
function photo(post, image) {
  const img = element('img');
  img.alt = image.alt;
  img.loading = 'lazy';
  img.src = './images/' + post.version + '/' + image.file;
  return img;
}
function postURL(post) {
  return '?v=' + encodeURIComponent(post.version) + '&post=' + encodeURIComponent(post.id);
}
function card(post) {
  const link = element('a','','card');
  link.href = postURL(post);
  link.append(metadata(post),element('h2',post.title),element('p',post.summary));
  if (post.images?.length) {
    const image = post.images[0];
    link.append(photo(post,image));
    if (image.caption) link.append(element('small', image.caption, 'caption'));
  }
  link.append(element('span','자세히 보기 →','more'));
  link.onclick = event => {
    if (event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;
    event.preventDefault();
    history.pushState({fromFeed:true},'',link.href);
    show(post);
  };
  return link;
}
function show(post) {
  const content = byId('body');
  const heading = element('h2',post.title);
  heading.id = 'headline';
  content.replaceChildren(metadata(post),heading,element('p',post.summary));
  const section = (title,text) => content.append(element('h3',title),element('p',text));
  if (post.before) section('변경 전',post.before);
  section('변경 내용',post.change);
  for (const image of post.images || []) {
    const button = element('button','','shot');
    const img = photo(post,image);
    button.append(img);
    button.onclick = () => {
      const large = zoom.querySelector('img');
      large.alt = image.alt;
      large.src = img.src;
      zoom.showModal();
    };
    content.append(button);
    if (image.caption) content.append(element('small', image.caption, 'caption'));
  }
  section('QA 확인 방법',post.check);
  byId('feedback').textContent = '';
  detail.showModal();
  detail.scrollTop = 0;
}
function route() {
  const params = new URLSearchParams(location.search);
  zoom.close();
  detail.close();
  if (!params.has('post')) return;
  const post = loaded.get(params.get('v'))?.find(p => p.id === params.get('post'));
  if (post) show(post);
  else note.textContent = '해당 글을 찾을 수 없습니다.';
}
function closeDetail() {
  if (history.state?.fromFeed) history.back();
  else {
    history.replaceState(null,'',location.pathname + '?v=' + encodeURIComponent(versions.value));
    detail.close();
  }
}
byId('back').onclick = closeDetail;
detail.oncancel = event => {event.preventDefault();closeDetail()};
detail.onclick = event => {
  if (event.target !== detail) return;
  const rect = detail.getBoundingClientRect();
  if (event.clientX < rect.left || event.clientX > rect.right ||
      event.clientY < rect.top || event.clientY > rect.bottom) closeDetail();
};
zoom.onclick = () => zoom.close();
window.addEventListener('popstate',route);
byId('copy').onclick = async () => {
  try {
    await navigator.clipboard.writeText(location.href);
    byId('feedback').textContent = '복사 완료';
  } catch { window.prompt('공유 링크',location.href); }
};

async function readRelease(release) {
  if (!loaded.has(release.version)) {
    const entries = await json(release.version);
    loaded.set(release.version,entries.map(post => ({...post,...release})));
  }
  return loaded.get(release.version);
}
async function more() {
  if (loading) return;
  loading = true;
  retry = false;
  next.hidden = true;
  note.textContent = '불러오는 중…';
  const recent = first && !filter;
  const cutoff = Date.now() - day;
  let count = 0;
  try {
    while (count < 20) {
      if (!pending.length) {
        const release = releases[releaseIndex];
        if (!release || (recent && Date.parse(release.at) < cutoff)) break;
        pending = [...await readRelease(release)];
        releaseIndex++;
        if (!pending.length) continue;
      }
      feed.append(card(pending.shift()));
      count++;
    }
    const hasMore = pending.length || releaseIndex < releases.length;
    if (!first && !filter) byId('period').textContent = '전체 내역 · 최신순';
    first = false;
    note.textContent = !feed.childElementCount ? '최근 24시간 동안 등록된 내역이 없습니다.' :
      hasMore ? '' : '모든 내역을 확인했습니다.';
    next.textContent = '이전 내역 더 보기';
    next.hidden = !hasMore;
  } catch {
    retry = true;
    note.textContent = '내역을 불러오지 못했습니다.';
    next.textContent = '다시 시도';
    next.hidden = false;
  } finally { loading = false; }
}
next.onclick = async () => {
  const reopen = retry && first;
  await more();
  if (reopen && !retry) route();
};
window.addEventListener('scroll',() => {
  const down = scrollY > lastScroll;
  lastScroll = scrollY;
  if (down && !retry && !next.hidden && !detail.open && next.getBoundingClientRect().top < innerHeight + 120) more();
},{passive:true});
versions.onchange = () => location.assign(versions.value ? '?v=' + versions.value : location.pathname);
byId('refresh').onclick = () => location.reload();

let start = null, distance = 0;
const hint = byId('pull');
function resetPull() { start = null; distance = 0; hint.textContent = ''; }
window.addEventListener('touchstart',event => {
  resetPull();
  if (event.touches.length === 1 && !detail.open && !loading && scrollY <= 0) start = event.touches[0].clientY;
},{passive:true});
window.addEventListener('touchmove',event => {
  if (start === null) return;
  if (event.touches.length !== 1) return resetPull();
  distance = event.touches[0].clientY - start;
  if (scrollY <= 0 && distance > 12) {
    if (event.cancelable) event.preventDefault();
    hint.textContent = distance > 80 ? '놓으면 새로고침' : '아래로 당겨 새로고침';
  } else hint.textContent = '';
},{passive:false});
window.addEventListener('touchcancel',resetPull);
window.addEventListener('touchend',() => {
  if (hint.textContent && distance > 80) location.reload();
  else if (distance < -40 && !next.hidden && next.getBoundingClientRect().top <= innerHeight) more();
  resetPull();
});
async function init() {
  try {
    releases = await json('versions');
    releases.sort((a,b) => Date.parse(b.at) - Date.parse(a.at));
    for (const r of releases) versions.add(new Option('v' + r.version,r.version));
    if (filter) {
      releases = releases.filter(r => r.version === filter);
      if (!releases.length) {
        note.textContent = '등록되지 않은 버전입니다.';
        next.textContent = '전체 내역 보기';
        next.hidden = false;
        next.onclick = () => location.assign(location.pathname);
        return;
      }
      versions.value = filter;
      byId('period').textContent = '버전별 내역';
    }
    await more();
    if (!retry) route();
  } catch {
    note.textContent = '버전 목록을 불러오지 못했습니다. 새로고침해 주세요.';
  }
}
init();
