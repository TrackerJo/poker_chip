import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:flutter/gestures.dart';
import 'package:flutter/rendering.dart' show PlatformViewHitTestBehavior;
import 'package:flutter/services.dart';

import 'kit.dart';

enum PresetAction {
  edit('Edit'),
  moveUp('Move up'),
  moveDown('Move down'),
  delete('Delete');

  const PresetAction(this.label);
  final String label;
}

class PresetMenu extends StatelessWidget {
  const PresetMenu({
    super.key,
    required this.label,
    required this.canMoveUp,
    required this.canMoveDown,
    required this.onSelected,
  });

  final String label;
  final bool canMoveUp, canMoveDown;
  final Future<void> Function(PresetAction) onSelected;

  @override
  Widget build(BuildContext context) {
    final actions = [
      PresetAction.edit,
      if (canMoveUp) PresetAction.moveUp,
      if (canMoveDown) PresetAction.moveDown,
      PresetAction.delete,
    ];
    if (!kIsWeb && (Platform.isIOS || Platform.isAndroid)) {
      return _NativePresetMenu(
        key: ValueKey((label, canMoveUp, canMoveDown, context.dark)),
        label: label,
        actions: actions,
        onSelected: onSelected,
      );
    }
    return PopupMenuButton<PresetAction>(
      tooltip: label,
      onSelected: onSelected,
      itemBuilder: (_) => [
        for (final action in actions)
          PopupMenuItem(value: action, child: Text(action.label)),
      ],
    );
  }
}

const _viewType = 'com.kazoom.klippy/preset_menu';
final _gestures = {
  Factory<OneSequenceGestureRecognizer>(EagerGestureRecognizer.new),
};

class _NativePresetMenu extends StatefulWidget {
  const _NativePresetMenu({
    required super.key,
    required this.label,
    required this.actions,
    required this.onSelected,
  });

  final String label;
  final List<PresetAction> actions;
  final Future<void> Function(PresetAction) onSelected;

  @override
  State<_NativePresetMenu> createState() => _NativePresetMenuState();
}

class _NativePresetMenuState extends State<_NativePresetMenu> {
  MethodChannel? _channel;

  void _connect(int id) {
    if (!mounted) return;
    _channel = MethodChannel('$_viewType/$id')
      ..setMethodCallHandler((call) async {
        if (call.method != 'select') throw MissingPluginException();
        for (final action in widget.actions) {
          if (action.name == call.arguments) {
            await widget.onSelected(action);
            break;
          }
        }
      });
  }

  @override
  void dispose() {
    _channel?.setMethodCallHandler(null);
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final params = {
      'label': widget.label,
      'dark': context.dark,
      'items': [
        for (final action in widget.actions)
          {'id': action.name, 'label': action.label},
      ],
    };
    final direction = Directionality.of(context);
    return SizedBox.square(
      dimension: 48,
      child: Platform.isIOS
          ? UiKitView(
              viewType: _viewType,
              creationParams: params,
              creationParamsCodec: const StandardMessageCodec(),
              layoutDirection: direction,
              gestureRecognizers: _gestures,
              onPlatformViewCreated: _connect,
            )
          : PlatformViewLink(
              viewType: _viewType,
              surfaceFactory: (context, controller) => AndroidViewSurface(
                controller: controller as AndroidViewController,
                hitTestBehavior: PlatformViewHitTestBehavior.opaque,
                gestureRecognizers: _gestures,
              ),
              onCreatePlatformView: (view) =>
                  PlatformViewsService.initExpensiveAndroidView(
                      id: view.id,
                      viewType: _viewType,
                      layoutDirection: direction,
                      creationParams: params,
                      creationParamsCodec: const StandardMessageCodec(),
                      onFocus: () => view.onFocusChanged(true),
                    )
                    ..addOnPlatformViewCreatedListener(
                      view.onPlatformViewCreated,
                    )
                    ..addOnPlatformViewCreatedListener(_connect)
                    ..create(),
            ),
    );
  }
}
