'use strict';
const readKey = 'linux-cam.project.read.v1';
const marks = new Set();
const storageNote = document.getElementById('storage-note');
try {
  const saved = JSON.parse(localStorage.getItem(readKey) || '[]');
  if (Array.isArray(saved)) for (const id of saved) if (typeof id === 'string') marks.add(id);
} catch (error) { storageNote.hidden = false; }
for (const checkbox of document.querySelectorAll('[data-read-id]')) {
  const id = checkbox.dataset.readId;
  checkbox.checked = marks.has(id);
  checkbox.addEventListener('change', () => {
    if (checkbox.checked) marks.add(id); else marks.delete(id);
    try { localStorage.setItem(readKey, JSON.stringify([...marks])); }
    catch (error) { storageNote.hidden = false; }
  });
}
