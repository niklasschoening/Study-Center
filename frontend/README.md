# Study-Center Frontend

Electron + React Frontend für Study-Center.

## 🏗️ Struktur

```
frontend/
├── src/
│   ├── main.ts           # Electron main process
│   ├── renderer.tsx      # React entry point
│   ├── components/       # React components
│   ├── services/         # API services
│   ├── models/           # TypeScript interfaces
│   ├── utils/            # Utility functions
│   └── styles/           # CSS/Tailwind styles
├── public/
│   └── index.html        # HTML template
├── package.json
├── tsconfig.json
└── webpack.config.js
```

## 🚀 Development

### Install Dependencies
```bash
npm install
```

### Development Mode
```bash
# Build frontend (watch mode)
npm run dev

# Start Electron
npm start
```

### Production Build
```bash
npm run build
```

## 📦 Packaging

### macOS
```bash
npm run package:mac
```

### Windows
```bash
npm run package:win
```

## 🧪 Testing

```bash
npm test
```

## 📝 Development Status

- [x] Basic structure
- [x] Electron setup
- [x] React setup
- [x] TypeScript configuration
- [ ] Backend service (Step 3)
- [ ] Dashboard component (Step 18)
