package com.kazoom.klippy

import android.app.Activity
import android.app.AlertDialog
import android.content.DialogInterface
import android.text.InputType
import android.view.WindowManager
import android.view.inputmethod.EditorInfo
import android.widget.EditText
import android.widget.FrameLayout
import androidx.core.widget.doAfterTextChanged
import io.flutter.plugin.common.BinaryMessenger
import io.flutter.plugin.common.MethodCall
import io.flutter.plugin.common.MethodChannel
import kotlin.math.roundToInt

internal class NativeDialogs(private val activity: Activity, messenger: BinaryMessenger) {
    private val channel = MethodChannel(messenger, "com.kazoom.klippy/dialogs")
    private var activeDialog: AlertDialog? = null

    init {
        channel.setMethodCallHandler(::show)
    }

    private fun show(call: MethodCall, result: MethodChannel.Result) {
        val isPrompt = call.method == "prompt"
        if (!isPrompt && call.method != "confirm") {
            result.notImplemented()
            return
        }
        var answer: Any? = if (isPrompt) null else false
        if (activity.isFinishing || activity.isDestroyed || activeDialog != null) {
            result.success(answer)
            return
        }

        val theme = if (call.argument<Boolean>("dark") == true) {
            android.R.style.Theme_Material_Dialog_Alert
        } else {
            android.R.style.Theme_Material_Light_Dialog_Alert
        }
        val builder = AlertDialog.Builder(activity, theme)
            .setTitle(call.argument<String>("title"))
            .setNegativeButton("Cancel", null)

        if (isPrompt) {
            val secret = call.argument<Boolean>("secret") == true
            val field = EditText(builder.context).apply {
                setSingleLine()
                inputType = InputType.TYPE_CLASS_TEXT or if (secret) {
                    InputType.TYPE_TEXT_VARIATION_PASSWORD
                } else {
                    InputType.TYPE_TEXT_FLAG_AUTO_CORRECT
                }
                imeOptions = EditorInfo.IME_ACTION_DONE
                hint = call.argument<String>("hint")
                setText(call.argument<String>("initial").orEmpty())
                setSelection(length())
            }
            fun canSubmit() = if (secret) field.length() > 0 else field.text.isNotBlank()

            val content = FrameLayout(builder.context).apply {
                val padding = (24 * resources.displayMetrics.density).roundToInt()
                setPadding(padding, 0, padding, 0)
                addView(field, FrameLayout.LayoutParams(
                    FrameLayout.LayoutParams.MATCH_PARENT,
                    FrameLayout.LayoutParams.WRAP_CONTENT,
                ))
            }
            val dialog = builder.setView(content).setPositiveButton("Done", null).create()
            dialog.setOnShowListener {
                val done = dialog.getButton(DialogInterface.BUTTON_POSITIVE)
                done.isEnabled = canSubmit()
                field.doAfterTextChanged { done.isEnabled = canSubmit() }
                done.setOnClickListener {
                    if (canSubmit()) {
                        answer = field.text.toString()
                        dialog.dismiss()
                    }
                }
                field.setOnEditorActionListener { _, action, _ ->
                    if (action != EditorInfo.IME_ACTION_DONE) return@setOnEditorActionListener false
                    done.performClick()
                    true
                }
            }
            field.requestFocus()
            dialog.window?.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE)
            activeDialog = dialog
        } else {
            activeDialog = builder
                .setMessage(call.argument<String>("detail"))
                .setPositiveButton(call.argument<String>("label")) { _, _ -> answer = true }
                .create()
        }

        activeDialog?.apply {
            setCanceledOnTouchOutside(true)
            setOnDismissListener {
                activeDialog = null
                result.success(answer)
            }
            show()
        }
    }

    fun close() {
        activeDialog?.dismiss()
        channel.setMethodCallHandler(null)
    }
}
