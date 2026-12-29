package com.kazoom.klippy

import android.content.Context
import android.content.res.ColorStateList
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.widget.ImageButton
import android.widget.ImageView
import androidx.appcompat.view.ContextThemeWrapper
import androidx.appcompat.widget.PopupMenu
import androidx.appcompat.widget.TooltipCompat
import com.google.android.material.R as MaterialR
import com.google.android.material.color.MaterialColors
import io.flutter.plugin.common.BinaryMessenger
import io.flutter.plugin.common.MethodChannel
import io.flutter.plugin.common.StandardMessageCodec
import io.flutter.plugin.platform.PlatformView
import io.flutter.plugin.platform.PlatformViewFactory

internal class PresetMenuFactory(private val messenger: BinaryMessenger) :
    PlatformViewFactory(StandardMessageCodec.INSTANCE) {
    companion object {
        const val VIEW_TYPE = "com.kazoom.klippy/preset_menu"
    }

    override fun create(context: Context, viewId: Int, args: Any?): PlatformView {
        val arguments = args as? Map<*, *> ?: emptyMap<String, Any>()
        val theme = if (arguments["dark"] == true) MaterialR.style.Theme_Material3_Dark
                    else MaterialR.style.Theme_Material3_Light
        return PresetMenuView(
            ContextThemeWrapper(context, theme),
            arguments,
            MethodChannel(messenger, "$VIEW_TYPE/$viewId"),
        )
    }
}

private class PresetMenuView(
    context: Context,
    arguments: Map<*, *>,
    channel: MethodChannel,
) : PlatformView {
    private val button = ImageButton(context).apply {
        contentDescription = arguments["label"] as? String
        TooltipCompat.setTooltipText(this, contentDescription)
        setImageResource(R.drawable.ic_preset_overflow)
        scaleType = ImageView.ScaleType.CENTER
        imageTintList = ColorStateList.valueOf(MaterialColors.getColor(this, MaterialR.attr.colorOnSurfaceVariant))
        val background = TypedValue()
        context.theme.resolveAttribute(android.R.attr.selectableItemBackgroundBorderless, background, true)
        setBackgroundResource(background.resourceId)
    }

    private val popup = PopupMenu(context, button, Gravity.END).apply {
        val items = (arguments["items"] as? List<*>)?.filterIsInstance<Map<*, *>>().orEmpty()
        items.forEachIndexed { index, item ->
            menu.add(0, index, index, item["label"] as String)
        }
        setOnMenuItemClickListener { item ->
            channel.invokeMethod("select", items[item.itemId]["id"])
            true
        }
    }

    init {
        button.setOnClickListener { popup.show() }
    }

    override fun getView(): View = button

    override fun dispose() {
        popup.dismiss()
    }
}
