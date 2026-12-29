package com.kazoom.klippy

import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.MethodChannel

class MainActivity : FlutterActivity() {
    private var nativeDialogs: NativeDialogs? = null
    private var presetChannel: MethodChannel? = null
    private var presetSheet: PresetSheet? = null

    override fun configureFlutterEngine(flutterEngine: FlutterEngine) {
        super.configureFlutterEngine(flutterEngine)
        nativeDialogs = NativeDialogs(this, flutterEngine.dartExecutor.binaryMessenger)
        flutterEngine.platformViewsController.registry.registerViewFactory(
            PresetMenuFactory.VIEW_TYPE,
            PresetMenuFactory(flutterEngine.dartExecutor.binaryMessenger),
        )
        val channel = MethodChannel(flutterEngine.dartExecutor.binaryMessenger, "com.kazoom.klippy/preset_sheet")
        presetChannel = channel
        channel.setMethodCallHandler { call, result ->
            when {
                call.method != "show" -> result.notImplemented()
                isFinishing || isDestroyed || presetSheet != null -> result.success(false)
                else -> {
                    val sheet = PresetSheet(
                        this,
                        channel,
                        dark = call.argument<Boolean>("dark") == true,
                        title = call.argument<String>("title") ?: "New preset",
                        initialName = call.argument<String>("name").orEmpty(),
                        initialUrl = call.argument<String>("url") ?: "https://",
                    )
                    presetSheet = sheet
                    sheet.setOnDismissListener {
                        presetSheet = null
                        result.success(true)
                    }
                    sheet.show()
                }
            }
        }
    }

    override fun cleanUpFlutterEngine(flutterEngine: FlutterEngine) {
        nativeDialogs?.close()
        nativeDialogs = null
        presetSheet?.dismiss()
        presetChannel?.setMethodCallHandler(null)
        presetChannel = null
        super.cleanUpFlutterEngine(flutterEngine)
    }
}
