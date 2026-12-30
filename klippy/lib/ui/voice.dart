import 'package:flutter/services.dart';
import '../core/mail.dart';
import 'kit.dart';

class VoicePage extends StatelessWidget {
  const VoicePage({super.key});
  @override
  Widget build(BuildContext context) {
    final a = context.app, m = a.mail;
    if (m.uid == null) return const LoginPage();
    if (m.erasing) {
      return const SheetPage('Voice', [
        LinearProgressIndicator(),
        gap,
        Detail('Deleting your account…'),
      ]);
    }
    return SheetPage('Voice', [
      Group([
        Entry(
          m.name.isEmpty ? 'Choose a display name' : m.name,
          subtitle: 'Edit display name',
          icon: CupertinoIcons.person_circle,
          tap: () async {
            final value = await prompt(
              context,
              'Display name',
              initial: m.name,
            );
            if (value != null && context.mounted) {
              await context.run(() => m.rename(value));
            }
          },
        ),
        Entry(
          'Friends',
          icon: CupertinoIcons.person_2,
          subtitle:
              '${m.friends.length} friends · ${m.contacts.where((c) => c["state"] == "incoming").length} invitations',
          tap: () => context.push(const FriendsPage()),
        ),
        Entry(
          'Notifications',
          icon: CupertinoIcons.bell,
          end: Switch.adaptive(
            value: m.notifications,
            onChanged: (v) => context.run(() => m.setNotifications(v)),
          ),
        ),
      ]),
      const Section('Mailbox'),
      if (!Mail.deliveryEnabled)
        const Notice(
          'Voice delivery is not enabled on this server. Recordings will stay queued on this phone.',
        ),
      const Detail(
        'Record and listen on your puck. Notes stay in the mailbox for 30 days.',
      ),
      if (m.problem != null) Notice(m.problem!, retry: m.refresh),
      if (a.issue != null && a.online) Notice(a.issue!, retry: a.sync),
      gap,
      if (m.timeline.isEmpty)
        const Panel(
          feature: Feature.voice,
          Column(
            children: [
              BadgeIcon(Feature.voice),
              gap,
              Text('No notes yet', style: headline),
              small,
              Detail(
                'Add a friend to send your first voice note.',
                center: true,
              ),
            ],
          ),
        )
      else
        Group([for (final note in m.timeline) NoteRow(note)]),
      gap,
      ActionButton(
        m.uploading ? 'Sending…' : 'Sync mailbox',
        m.uploading
            ? null
            : () async {
                await m.upload(retry: true);
                await m.refresh();
                await a.sync();
              },
        secondary: true,
      ),
      gap,
      ActionButton(
        'Sign out',
        a.busy || m.uploading
            ? null
            : () async {
                if (await confirm(
                  context,
                  'Sign out?',
                  'This clears cached contacts and notes, including ${m.outbox.length} queued recordings on this phone. Copies already delivered to a puck stay there.',
                  'Sign out',
                  destructive: true,
                )) {
                  if (a.busy) {
                    throw const Problem(
                      'Wait for sync to finish and try again.',
                    );
                  }
                  await m.logout();
                  await a.sync();
                }
              },
        secondary: true,
      ),
      gap,
      Group([
        Entry(
          'Delete account',
          danger: true,
          tap: () async {
            if (!await confirm(
                  context,
                  'Delete your account?',
                  'This permanently deletes your sign-in, profile, friendships, mailbox and queued recordings. Other people keep delivered copies. Games, links and Spotify stay on this phone.',
                  'Delete account',
                  destructive: true,
                ) ||
                !context.mounted) {
              return;
            }
            final password = await prompt(
              context,
              'Confirm your password',
              secret: true,
            );
            if (password == null || !context.mounted) return;
            if (a.busy) {
              context.toast('Wait for sync to finish and try again.');
              return;
            }
            if (await context.run(() => m.erase(password))) await a.sync();
          },
        ),
      ]),
    ]);
  }
}

class NoteRow extends StatelessWidget {
  const NoteRow(this.note, {super.key});
  final Json note;
  static const labels = {
    'queued': 'Waiting to send',
    'accepted': 'Accepted by server',
    'delivered': 'Delivered to puck',
    'played': 'Played',
    'failed': 'Failed',
  };
  @override
  Widget build(BuildContext context) {
    final m = context.app.mail;
    final sent = note['sender'] == m.uid;
    final ids = (note['to'] as List? ?? []).cast<String>();
    final title = sent
        ? 'To ${ids.map(m.label).join(", ")}'
        : 'From ${m.label(note["sender"])}';
    final detail = note['receipts'] == null
        ? labels[note['state']]
        : ids
              .map((id) => '${m.label(id)} · ${labels[note["receipts"][id]]}')
              .join('\n');
    return Entry(
      title,
      subtitle:
          '${note["seconds"]}s · ${when(note["created"])}\n$detail${note["reason"] == null ? "" : "\n${note["reason"]}"}',
      icon: sent
          ? CupertinoIcons.arrow_up_circle
          : CupertinoIcons.arrow_down_circle,
      end: PopupMenuButton<String>(
        tooltip: 'Note options',
        onSelected: (value) async {
          if (value == 'Retry') {
            await context.run(() => m.upload(retry: true));
            return;
          }
          if (await confirm(
                context,
                'Delete note?',
                m.outbox.contains(note)
                    ? 'This cancels retries and deletes the queued recording.'
                    : 'Remove your mailbox copy. This cannot recall another person’s copy or a note on a puck.',
                'Delete',
                destructive: true,
              ) &&
              context.mounted) {
            await context.run(() => m.delete(note));
          }
        },
        itemBuilder: (_) => [
          if (m.outbox.contains(note))
            const PopupMenuItem(value: 'Retry', child: Text('Retry')),
          const PopupMenuItem(value: 'Delete', child: Text('Delete')),
        ],
      ),
    );
  }
}

class FriendsPage extends StatelessWidget {
  const FriendsPage({super.key});
  @override
  Widget build(BuildContext context) {
    final m = context.app.mail;
    Future<void> action(String op, String id) async {
      if (['block', 'remove'].contains(op) &&
          !await confirm(
            context,
            'Change friendship?',
            'This removes the connection. Delivered copies will stay on each puck.',
            op == 'block' ? 'Block' : 'Remove',
            destructive: true,
          )) {
        return;
      }
      if (context.mounted) await context.run(() => m.changeFriend(op, id));
    }

    return SheetPage('Friends', [
      Group([
        Entry(
          'Your friend code',
          subtitle: m.uid,
          icon: CupertinoIcons.doc_on_doc,
          tap: () {
            Clipboard.setData(ClipboardData(text: m.uid!));
            context.toast('Code copied');
          },
        ),
      ]),
      gap,
      ActionButton('Invite a friend', () async {
        final id = await prompt(context, 'Enter friend code');
        if (id != null) await action('invite', id);
      }),
      for (final section in {
        'incoming': 'Invitations',
        'accepted': 'Friends',
        'sent': 'Waiting for a reply',
        'blocked': 'Blocked',
      }.entries)
        if (m.contacts.any((c) => c['state'] == section.key)) ...[
          Section(section.value),
          Group([
            for (final c in m.contacts.where((c) => c['state'] == section.key))
              Entry(
                c['name'],
                icon: CupertinoIcons.person_circle,
                end: PopupMenuButton<String>(
                  tooltip: 'Manage ${c["name"]}',
                  onSelected: (op) => action(op, c['id']),
                  itemBuilder: (_) => [
                    if (section.key == 'incoming')
                      const PopupMenuItem(
                        value: 'accept',
                        child: Text('Accept'),
                      ),
                    PopupMenuItem(
                      value: 'remove',
                      child: Text(
                        section.key == 'blocked'
                            ? 'Unblock'
                            : section.key == 'incoming'
                            ? 'Decline'
                            : 'Remove',
                      ),
                    ),
                    if (section.key != 'blocked')
                      const PopupMenuItem(value: 'block', child: Text('Block')),
                  ],
                ),
              ),
          ]),
        ],
    ]);
  }
}

class LoginPage extends StatefulWidget {
  const LoginPage({super.key});
  @override
  State<LoginPage> createState() => _LoginPageState();
}

class _LoginPageState extends State<LoginPage> {
  bool create = false;
  String email = '', password = '', name = '';
  @override
  Widget build(BuildContext context) {
    final m = context.app.mail;
    return SheetPage('Voice', [
      const Panel(
        feature: Feature.voice,
        Column(
          children: [
            BadgeIcon(Feature.voice),
            gap,
            Text('Voice notes', style: headline),
            small,
            Detail(
              'Sign in to add friends and exchange 10-second recordings between pucks.',
              center: true,
            ),
          ],
        ),
      ),
      gap,
      if (!m.ready)
        Notice(
          m.problem ??
              (Mail.enabled
                  ? 'Connecting to the mailbox…'
                  : 'Mailbox setup is missing from this build.'),
        )
      else ...[
        TextField(
          decoration: const InputDecoration(labelText: 'Email'),
          keyboardType: TextInputType.emailAddress,
          autocorrect: false,
          onChanged: (v) => email = v,
        ),
        gap,
        TextField(
          decoration: const InputDecoration(labelText: 'Password'),
          obscureText: true,
          onChanged: (v) => password = v,
        ),
        if (create) ...[
          gap,
          TextField(
            decoration: const InputDecoration(labelText: 'Display name'),
            onChanged: (v) => name = v,
          ),
        ],
        gap,
        ActionButton(create ? 'Create account' : 'Sign in', () async {
          if (email.trim().isEmpty ||
              password.length < 6 ||
              (create && name.trim().isEmpty)) {
            throw const Problem(
              'Enter your details and a password of at least six characters.',
            );
          }
          await m.login(email.trim(), password, create ? name.trim() : null);
        }),
        TextButton(
          onPressed: () => setState(() => create = !create),
          child: Text(
            create ? 'Already have an account? Sign in' : 'Create an account',
          ),
        ),
        if (!create)
          TextButton(
            onPressed: () async {
              if (await context.run(() => m.resetPassword(email)) &&
                  context.mounted) {
                context.toast(
                  'If you have an account, check your email for a reset link.',
                );
              }
            },
            child: const Text('Forgot password?'),
          ),
      ],
    ]);
  }
}
