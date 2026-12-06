import { createSession } from '@nvidia/cloudxr';
import cloudXrPackage from '@nvidia/cloudxr/package.json';

// Placeholder page: checks that CloudXR.js is bundled, and that the browser can run an immersive WebXR session.
async function showStatus() {
  const lines = [
    `CloudXR.js ${cloudXrPackage.version}:${typeof createSession === 'function' ? 'loaded' : 'missing'}`,
    `Secure context: ${window.isSecureContext ? 'yes' : 'no (WebXR needs localhost or HTTPS)'}`,
  ];

  let isVrSupported = false;
  try {
    isVrSupported = (await navigator.xr?.isSessionSupported('immersive-vr')) ?? false;
  } catch (error) {
    lines.push(`WebXR error: ${error}`);
  }
  lines.push(`Immersive VR: ${isVrSupported ? 'supported' : 'not supported'}`);

  document.getElementById('status')!.textContent = lines.join('\n');
}

showStatus();
