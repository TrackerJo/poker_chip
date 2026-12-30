import 'package:flutter/cupertino.dart'
    show CupertinoColors, CupertinoDynamicColor, CupertinoIcons;
import 'package:flutter/foundation.dart' show kIsWeb;
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:intl/intl.dart';
import '../core/companion.dart';
export 'package:flutter/cupertino.dart' show CupertinoIcons;
export 'package:flutter/material.dart';
export '../core/companion.dart';
export '../core/store.dart';

class Scope extends InheritedNotifier<Companion> {
  const Scope({required Companion model, required super.child, super.key})
    : super(notifier: model);
}

extension UI on BuildContext {
  Companion get app => dependOnInheritedWidgetOfExactType<Scope>()!.notifier!;
  bool get dark => Theme.of(this).brightness == Brightness.dark;
  Color get muted => dark ? const Color(0xffbdbdc6) : const Color(0xff565763);
  Color get tint => dark ? const Color(0xff68b5ff) : const Color(0xff005dc4);
  void push(Widget page) =>
      Navigator.of(this).push(MaterialPageRoute(builder: (_) => page));
  void toast(String message) {
    ScaffoldMessenger.of(this)
      ..hideCurrentSnackBar()
      ..showSnackBar(
        SnackBar(content: Text(message), behavior: SnackBarBehavior.floating),
      );
  }

  Future<bool> run(Future<dynamic> Function() action) async {
    try {
      await action();
      return true;
    } catch (e) {
      if (mounted) toast(failure(e));
      return false;
    }
  }
}

ThemeData brand(Brightness brightness) {
  final dark = brightness == Brightness.dark;
  final background = dark ? Colors.black : Colors.white;
  final surface = dark ? const Color(0xff17181b) : const Color(0xfff7f8fa);
  final ink = dark ? Colors.white : Colors.black;
  final primary = Color(dark ? 0xff78bbff : 0xff0064d8);
  return ThemeData(
    brightness: brightness,
    scaffoldBackgroundColor: background,
    colorScheme:
        ColorScheme.fromSeed(
          seedColor: primary,
          brightness: brightness,
        ).copyWith(
          surface: background,
          surfaceContainerLow: surface,
          onSurface: ink,
          primary: primary,
        ),
    splashFactory: NoSplash.splashFactory,
    appBarTheme: AppBarTheme(
      backgroundColor: background,
      surfaceTintColor: Colors.transparent,
      titleTextStyle: TextStyle(
        color: ink,
        fontWeight: FontWeight.w600,
        fontSize: 17,
      ),
    ),
    inputDecorationTheme: InputDecorationTheme(
      filled: true,
      fillColor: surface,
      border: OutlineInputBorder(
        borderSide: BorderSide.none,
        borderRadius: BorderRadius.circular(16),
      ),
    ),
    filledButtonTheme: FilledButtonThemeData(
      style: FilledButton.styleFrom(
        minimumSize: const Size(48, 54),
        textStyle: const TextStyle(fontSize: 17, fontWeight: FontWeight.w700),
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(18)),
      ),
    ),
  );
}

String when(int? ms) {
  if (ms == null) return 'Never synced';
  final d = DateTime.fromMillisecondsSinceEpoch(ms);
  final diff = DateTime.now().difference(d);
  if (diff.inSeconds < 60) return 'Just now';
  if (diff.inMinutes < 60) return '${diff.inMinutes} min ago';
  if (diff.inHours < 24) return '${diff.inHours} hr ago';
  return DateFormat.yMMMd().format(d);
}

const gap = SizedBox(height: 14);
const small = SizedBox(height: 7);
const headline = TextStyle(
  fontSize: 24,
  fontWeight: FontWeight.w700,
  letterSpacing: -.4,
);

class Detail extends StatelessWidget {
  const Detail(this.text, {super.key, this.center = false});
  final String text;
  final bool center;
  @override
  Widget build(BuildContext context) => Text(
    text,
    textAlign: center ? TextAlign.center : null,
    style: TextStyle(color: context.muted, fontSize: 15, height: 1.32),
  );
}

class Section extends StatelessWidget {
  const Section(this.title, {super.key});
  final String title;
  @override
  Widget build(BuildContext context) => Padding(
    padding: const EdgeInsets.fromLTRB(5, 24, 5, 10),
    child: Text(
      title,
      style: const TextStyle(
        fontSize: 21,
        fontWeight: FontWeight.w700,
        letterSpacing: -.45,
      ),
    ),
  );
}

class SheetPage extends StatelessWidget {
  const SheetPage(this.title, this.children, {super.key, this.action});
  final String title;
  final List<Widget> children;
  final Widget? action;
  @override
  Widget build(BuildContext context) => Scaffold(
    appBar: AppBar(title: Text(title), centerTitle: true, actions: [?action]),
    body: SafeArea(
      top: false,
      child: Center(
        child: ConstrainedBox(
          constraints: const BoxConstraints(maxWidth: 620),
          child: ListView(
            padding: const EdgeInsets.fromLTRB(20, 14, 20, 40),
            children: children,
          ),
        ),
      ),
    ),
  );
}

class Panel extends StatelessWidget {
  const Panel(
    this.child, {
    super.key,
    this.tap,
    this.padding = 18,
    this.radius = 24,
    this.feature,
  });
  final Widget child;
  final VoidCallback? tap;
  final double padding, radius;
  final Feature? feature;
  @override
  Widget build(BuildContext context) {
    final content = Padding(padding: EdgeInsets.all(padding), child: child);
    return Material(
      shape: RoundedSuperellipseBorder(
        borderRadius: BorderRadius.circular(radius),
      ),
      clipBehavior: Clip.antiAlias,
      color:
          feature?.fill(context) ??
          Theme.of(context).colorScheme.surfaceContainerLow,
      child: tap == null ? content : InkWell(onTap: tap, child: content),
    );
  }
}

class Entry extends StatelessWidget {
  const Entry(
    this.title, {
    super.key,
    this.subtitle,
    this.icon,
    this.lead,
    this.tap,
    this.end,
    this.danger = false,
  });
  final String title;
  final String? subtitle;
  final IconData? icon;
  final Widget? lead, end;
  final VoidCallback? tap;
  final bool danger;
  @override
  Widget build(BuildContext context) => InkWell(
    onTap: tap,
    child: Padding(
      padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 13),
      child: ConstrainedBox(
        constraints: const BoxConstraints(minHeight: 30),
        child: Row(
          children: [
            if (icon != null || lead != null) ...[
              lead ??
                  Icon(
                    icon,
                    color: danger
                        ? Theme.of(context).colorScheme.error
                        : context.tint,
                  ),
              const SizedBox(width: 13),
            ],
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    title,
                    style: TextStyle(
                      fontSize: 17,
                      fontWeight: FontWeight.w600,
                      color: danger
                          ? Theme.of(context).colorScheme.error
                          : null,
                    ),
                  ),
                  if (subtitle != null) ...[
                    const SizedBox(height: 3),
                    Detail(subtitle!),
                  ],
                ],
              ),
            ),
            const SizedBox(width: 6),
            if (end != null)
              end!
            else if (tap != null)
              Icon(
                CupertinoIcons.chevron_right,
                size: 17,
                color: context.muted,
              ),
          ],
        ),
      ),
    ),
  );
}

class Group extends StatelessWidget {
  const Group(this.children, {super.key});
  final List<Widget> children;
  @override
  Widget build(BuildContext context) => Panel(
    Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        for (final (i, w) in children.indexed) ...[
          if (i > 0)
            const Divider(height: 1, indent: 16, endIndent: 16, thickness: .4),
          w,
        ],
      ],
    ),
    padding: 0,
  );
}

class ActionButton extends StatefulWidget {
  const ActionButton(
    this.title,
    this.action, {
    super.key,
    this.secondary = false,
    this.danger = false,
  });
  final String title;
  final Future<dynamic> Function()? action;
  final bool secondary, danger;
  @override
  State<ActionButton> createState() => _ActionButtonState();
}

class _ActionButtonState extends State<ActionButton> {
  bool pending = false;
  @override
  Widget build(BuildContext context) {
    final scheme = Theme.of(context).colorScheme;
    return SizedBox(
      width: double.infinity,
      child: FilledButton(
        style: FilledButton.styleFrom(
          backgroundColor: widget.secondary
              ? scheme.surfaceContainerLow
              : widget.danger
              ? scheme.error
              : null,
          foregroundColor: widget.secondary
              ? scheme.primary
              : widget.danger
              ? scheme.onError
              : null,
        ),
        onPressed: pending || widget.action == null
            ? null
            : () async {
                setState(() => pending = true);
                await context.run(widget.action!);
                if (mounted) setState(() => pending = false);
              },
        child: pending
            ? const SizedBox.square(
                dimension: 20,
                child: CircularProgressIndicator.adaptive(strokeWidth: 2),
              )
            : Text(widget.title),
      ),
    );
  }
}

class Notice extends StatelessWidget {
  const Notice(this.message, {super.key, this.retry});
  final String message;
  final VoidCallback? retry;
  @override
  Widget build(BuildContext context) => Padding(
    padding: const EdgeInsets.symmetric(vertical: 10),
    child: Panel(
      Row(
        children: [
          Icon(
            CupertinoIcons.exclamationmark_circle,
            color: Theme.of(context).colorScheme.error,
          ),
          const SizedBox(width: 10),
          Expanded(child: Text(message)),
          if (retry != null)
            TextButton(onPressed: retry, child: const Text('Retry')),
        ],
      ),
      padding: 14,
    ),
  );
}

const _nativeDialogs = MethodChannel('com.kazoom.klippy/dialogs');

bool usesNativeDialogs(BuildContext context) =>
    !kIsWeb &&
    switch (Theme.of(context).platform) {
      TargetPlatform.iOS || TargetPlatform.android => true,
      _ => false,
    };

Future<bool> confirm(
  BuildContext context,
  String title,
  String detail,
  String label, {
  bool destructive = false,
}) async {
  if (usesNativeDialogs(context)) {
    return await _nativeDialogs.invokeMethod<bool>('confirm', {
          'title': title,
          'detail': detail,
          'label': label,
          'dark': context.dark,
          'destructive': destructive,
        }) ??
        false;
  }
  return await showAdaptiveDialog<bool>(
        context: context,
        builder: (ctx) => AlertDialog.adaptive(
          title: Text(title),
          content: Text(detail),
          actions: [
            TextButton(
              onPressed: () => Navigator.pop(ctx, false),
              child: const Text('Cancel'),
            ),
            TextButton(
              onPressed: () => Navigator.pop(ctx, true),
              child: Text(label),
            ),
          ],
        ),
      ) ??
      false;
}

Future<String?> prompt(
  BuildContext context,
  String title, {
  String initial = '',
  String? hint,
  bool secret = false,
}) async {
  String value(String s) => secret ? s : s.trim();
  if (usesNativeDialogs(context)) {
    final answer = await _nativeDialogs.invokeMethod<String>('prompt', {
      'title': title,
      'initial': initial,
      'hint': hint,
      'secret': secret,
      'dark': context.dark,
    });
    if (answer == null) return null;
    final text = value(answer);
    return text.isEmpty ? null : text;
  }

  var text = initial;
  return showDialog<String>(
    context: context,
    builder: (ctx) => AlertDialog(
      title: Text(title),
      content: TextFormField(
        initialValue: initial,
        obscureText: secret,
        autocorrect: !secret,
        enableSuggestions: !secret,
        autofocus: true,
        decoration: InputDecoration(hintText: hint),
        onChanged: (v) => text = v,
        onFieldSubmitted: (v) {
          if (value(v).isNotEmpty) Navigator.pop(ctx, value(v));
        },
      ),
      actions: [
        TextButton(
          onPressed: () => Navigator.pop(ctx),
          child: const Text('Cancel'),
        ),
        TextButton(
          onPressed: () {
            if (value(text).isNotEmpty) Navigator.pop(ctx, value(text));
          },
          child: const Text('Done'),
        ),
      ],
    ),
  );
}

enum Feature {
  games('Games', CupertinoIcons.plus_slash_minus, CupertinoColors.systemPurple),
  nfc('NFC', CupertinoIcons.radiowaves_right, CupertinoColors.systemBlue),
  music('Music', CupertinoIcons.music_note_2, CupertinoColors.systemPink),
  voice('Voice', CupertinoIcons.waveform, CupertinoColors.systemOrange);

  const Feature(this.label, this.symbol, this.color);
  final String label;
  final IconData symbol;
  final CupertinoDynamicColor color;

  Color fill(BuildContext context) => Color.alphaBlend(
    color.resolveFrom(context).withValues(alpha: context.dark ? .20 : .085),
    Theme.of(context).scaffoldBackgroundColor,
  );
}

class BadgeIcon extends StatelessWidget {
  const BadgeIcon(this.feature, {super.key, this.size = 48});
  final Feature feature;
  final double size;
  @override
  Widget build(BuildContext context) => Icon(
    feature.symbol,
    size: size,
    color: feature.color.resolveFrom(context),
  );
}

class Puck extends StatelessWidget {
  const Puck({super.key, this.height = 172, this.celebrate = false});
  final double height;
  final bool celebrate;
  @override
  Widget build(BuildContext context) => TweenAnimationBuilder<double>(
    key: ValueKey(celebrate),
    tween: Tween(begin: celebrate ? 0.8 : 1, end: 1),
    duration: MediaQuery.disableAnimationsOf(context)
        ? Duration.zero
        : const Duration(milliseconds: 580),
    curve: Curves.easeOutBack,
    builder: (_, value, child) => Transform.scale(scale: value, child: child),
    child: Stack(
      alignment: Alignment.center,
      children: [
        Positioned(
          bottom: height * .09,
          child: Container(
            width: height * .91,
            height: height * .12,
            decoration: BoxDecoration(
              borderRadius: BorderRadius.circular(100),
              boxShadow: [
                BoxShadow(
                  color: Colors.black.withValues(
                    alpha: context.dark ? 0.9 : .42,
                  ),
                  blurRadius: height * .13,
                  spreadRadius: height * .02,
                ),
              ],
            ),
          ),
        ),
        Image.asset(
          'assets/puck.png',
          height: height,
          excludeFromSemantics: true,
          filterQuality: FilterQuality.medium,
        ),
      ],
    ),
  );
}
