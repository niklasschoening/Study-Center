// Delete require cache for electron to get the internal module
delete require.cache[require.resolve('electron')];
// Now try again
const electron = require('electron');
console.log('electron type:', typeof electron);
console.log('electron:', electron);
