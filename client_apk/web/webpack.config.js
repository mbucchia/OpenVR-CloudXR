// Builds the web client.
// - "npm run dev-server" serves it on http://localhost:8080 for development. To use it from the headset, forward the
//   port with "adb reverse tcp:8080 tcp:8080": WebXR only works on localhost or HTTPS.
// - "npm run build" produces the files that the APK serves. The Gradle build passes --output-path to put them into the
//   APK assets.
const path = require('path');
const HtmlWebpackPlugin = require('html-webpack-plugin');

module.exports = (env, argv) => {
  const isDevelopment = argv.mode === 'development';
  return {
    entry: './src/main.ts',
    devtool: isDevelopment ? 'eval-source-map' : false,
    module: {
      rules: [{ test: /\.ts$/, use: 'ts-loader', exclude: /node_modules/ }],
    },
    resolve: {
      extensions: ['.ts', '.js'],
    },
    output: {
      path: path.resolve(__dirname, 'build'),
      // A new name for every build, so that the browser never uses a stale bundle from its cache.
      filename: 'bundle.[contenthash:8].js',
      clean: true,
    },
    plugins: [new HtmlWebpackPlugin({ template: './index.html' })],
    // The CloudXR.js bundle alone is above the default size limits.
    performance: { hints: false },
    devServer: {
      host: '0.0.0.0',
      port: 8080,
      allowedHosts: 'all',
      open: false,
    },
  };
};
