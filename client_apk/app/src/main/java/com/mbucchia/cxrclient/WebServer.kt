package com.mbucchia.cxrclient

import android.content.res.AssetManager
import android.util.Log
import java.io.BufferedReader
import java.io.FileNotFoundException
import java.io.IOException
import java.io.InputStreamReader
import java.io.OutputStream
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.ServerSocket
import java.net.Socket
import java.net.URLDecoder
import java.util.concurrent.ExecutorService
import java.util.concurrent.Executors
import kotlin.concurrent.thread

// A minimal HTTP server for the web client, which is in the APK assets (assets/web). It only listens on the loopback
// interface: the browser must open the page as http://localhost for WebXR to work, and nothing else should reach it.
class WebServer private constructor(private val assets: AssetManager) {
    companion object {
        // Fixed, because the page saves its settings per origin (host and port).
        const val PORT = 49180
        const val URL = "http://localhost:$PORT/"

        private const val TAG = "WebServer"
        private const val ASSETS_DIR = "web"

        private val CONTENT_TYPES = mapOf(
            "html" to "text/html; charset=utf-8",
            "js" to "text/javascript; charset=utf-8",
            "css" to "text/css; charset=utf-8",
            "json" to "application/json",
            "map" to "application/json",
            "wasm" to "application/wasm",
            "ico" to "image/x-icon",
            "png" to "image/png",
            "svg" to "image/svg+xml",
        )

        private var instance: WebServer? = null

        // Start the server, unless it is already running. Throws an IOException when the port cannot be used.
        @Synchronized
        fun start(assets: AssetManager) {
            if (instance == null) {
                instance = WebServer(assets).also { it.listen() }
            }
        }

        @Synchronized
        fun stop() {
            instance?.close()
            instance = null
        }
    }

    private val serverSocket = ServerSocket()
    private val executor: ExecutorService = Executors.newCachedThreadPool()

    private fun listen() {
        serverSocket.reuseAddress = true
        serverSocket.bind(InetSocketAddress(InetAddress.getByName("127.0.0.1"), PORT))
        Log.i(TAG, "Serving $URL")

        thread(name = TAG, isDaemon = true) {
            while (true) {
                val client = try {
                    serverSocket.accept()
                } catch (e: IOException) {
                    // The socket was closed.
                    break
                }
                executor.execute { handle(client) }
            }
        }
    }

    private fun close() {
        serverSocket.close()
        executor.shutdownNow()
        Log.i(TAG, "Stopped")
    }

    private fun handle(client: Socket) {
        client.use {
            try {
                client.soTimeout = 10_000
                val reader = BufferedReader(InputStreamReader(client.getInputStream(), Charsets.US_ASCII))
                val requestLine = reader.readLine() ?: return
                // We do not need the headers, but we must read them before answering.
                while (!reader.readLine().isNullOrEmpty()) {
                }

                val output = client.getOutputStream().buffered()
                val parts = requestLine.split(' ')
                val method = parts.getOrNull(0)
                if (parts.size < 3 || (method != "GET" && method != "HEAD")) {
                    sendResponse(output, 405, "Method Not Allowed", "text/plain", "Method Not Allowed".toByteArray())
                    return
                }

                val path = parts[1].substringBefore('?').substringBefore('#')
                val content = readAsset(path)
                if (content == null) {
                    sendResponse(output, 404, "Not Found", "text/plain", "Not Found".toByteArray())
                    return
                }
                val contentType = CONTENT_TYPES[path.substringAfterLast('.', "html")] ?: "application/octet-stream"
                sendResponse(output, 200, "OK", contentType, content, includeBody = method == "GET")
            } catch (e: IOException) {
                Log.w(TAG, "Failed to answer a request", e)
            }
        }
    }

    // The content of the file for a request path, or null when there is no such file.
    private fun readAsset(path: String): ByteArray? {
        val relativePath = URLDecoder.decode(path, "UTF-8").trimStart('/').ifEmpty { "index.html" }
        // Never leave the web client folder.
        if (relativePath.split('/').any { it == ".." || it.isEmpty() } || relativePath.contains('\\')) {
            return null
        }
        return try {
            assets.open("$ASSETS_DIR/$relativePath").use { it.readBytes() }
        } catch (e: FileNotFoundException) {
            null
        }
    }

    private fun sendResponse(
        output: OutputStream,
        status: Int,
        reason: String,
        contentType: String,
        body: ByteArray,
        includeBody: Boolean = true,
    ) {
        val headers = "HTTP/1.1 $status $reason\r\n" +
            "Content-Type: $contentType\r\n" +
            "Content-Length: ${body.size}\r\n" +
            // The bundle has a new name for every build, and the files are local: always check for a newer page.
            "Cache-Control: no-cache\r\n" +
            "Connection: close\r\n" +
            "\r\n"
        output.write(headers.toByteArray(Charsets.US_ASCII))
        if (includeBody) {
            output.write(body)
        }
        output.flush()
    }
}
